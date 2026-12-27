#include "Tables.h"

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

#include <Asset/AssetManager.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    LogStr( NotRead,     " couldn't be read" );
    LogStr( NotAnID,     "a link to a row is its ID, a word" );
    LogStr( EndlessLoop, " asks for a row of its own type while it is made, which would never end. Ask in its Load or later" );

    struct FoundTable {
        std::string Path;
        std::string RowType;
        std::vector<SavedRow> Rows;
        std::map<std::string, std::string> NewIDsByOldID;
    };

    struct TablesData {
        std::vector<FoundTable> Tables;
        std::vector<std::string> PathsNotRead;
        bool IsLoaded = false;
        bool HaveMistakes = false;

        std::unordered_map<std::type_index, Ref<void>> RowsByType;
        std::vector<Ref<void>> OldRows;
        std::map<std::string, std::string> StructsByRowType;
        std::set<std::pair<std::string, std::string>> ReportedIDs;
        std::map<std::string, bool> IsTypeInFiles;
    };

    static TablesData s_Data;
    static std::set<std::string> s_TypesBeingMade;

    static void LoadTablesOnce() {
        if (s_Data.IsLoaded)
            return;

        s_Data.IsLoaded = true;
        for (const AssetEntry& entry : AssetManager::GetAll()) {
            if (entry.Header.Type != DataTable::TypeName)
                continue;

            const Ref<DataTable> table = std::dynamic_pointer_cast<DataTable>(AssetManager::Load(entry));
            s_Data.HaveMistakes |= !table || table->AnalyzeForMistakes();

            if (table)
                s_Data.Tables.push_back({ entry.Path, table->GetRowType(), table->GetRows(), table->GetNewIDsByOldID() });
            else
                s_Data.PathsNotRead.push_back(entry.Path);
        }
    }

    static bool HasTableOf(const std::string& type) {
        return std::any_of(s_Data.Tables.begin(), s_Data.Tables.end(), [&](const FoundTable& found) { return found.RowType == type; });
    }

    // A table that couldn't be read is a better guess than another type
    static void ReportUnknownType(const std::string& type) {
        std::vector<std::string> types;
        for (const FoundTable& found : s_Data.Tables) {
            if (!found.RowType.empty())
                types.push_back(found.RowType);
        }

        std::string paths;
        for (const std::string& path : s_Data.PathsNotRead)
            paths += (paths.empty() ? ". " : ", ") + path;

        const std::string hint = paths.empty() ? SuggestClosest(type, types) : paths + LogStr::NotRead;
        LOG_ERR("[Tables] No data table has rows of the type %s%s\n", type.c_str(), hint.c_str());
    }

    // Throws, because a row that needs itself can't be given to anybody
    Tables::MakingScope::MakingScope(const std::string& type) : m_Type(type) {
        if (s_TypesBeingMade.insert(type).second)
            return;

        LOG_ERR("[Tables] A %s%s\n", type.c_str(), LogStr::EndlessLoop);
        throw std::logic_error(type + LogStr::EndlessLoop);
    }

    Tables::MakingScope::~MakingScope() {
        s_TypesBeingMade.erase(m_Type);
    }

    Ref<void>& Tables::GetSlot(const std::type_index& type) {
        return s_Data.RowsByType[type];
    }

    // In the order of the files, and those by path
    std::vector<Tables::FoundRow> Tables::FindRows(const std::string& type, const std::string& structName) {
        LoadTablesOnce();
        const auto [owner, isFirstSearch] = s_Data.StructsByRowType.insert({ type, structName });
        if (owner->second != structName) {
            LOG_ERR("[Tables] The structs %s and %s are both %s in a table, so the second one gets no rows. Put yours into a namespace\n", owner->second.c_str(), structName.c_str(), type.c_str());
            return {};
        }

        if (isFirstSearch && !HasTableOf(type))
            ReportUnknownType(type);

        std::vector<FoundRow> rows;
        std::map<std::string, std::string> pathsByID;
        for (const FoundTable& found : s_Data.Tables) {
            if (found.RowType != type)
                continue;

            for (const SavedRow& row : found.Rows) {
                const auto [first, isNew] = pathsByID.insert({ row.ID, found.Path });
                if (isNew)
                    rows.push_back({ row.ID, found.Path, row.GetFields() });
                else if (isFirstSearch)
                    LOG_ERR("[Tables] %s is in %s and again in %s. The first one is used\n", row.ID.c_str(), first->second.c_str(), found.Path.c_str());
            }
        }

        return rows;
    }

    static std::vector<std::string> GetIDs(const std::string& type) {
        std::vector<std::string> ids;
        for (const FoundTable& found : s_Data.Tables) {
            if (found.RowType != type)
                continue;

            for (const SavedRow& row : found.Rows)
                ids.push_back(row.ID);
        }

        return ids;
    }

    // An ID can be renamed several times, one after the other. Empty if no row is at the end
    static std::string FollowRenames(const std::map<std::string, std::string>& newIDs, const std::unordered_map<std::string, size_t>& indicesByID, std::string id) {
        for (size_t i = 0; i < newIDs.size() && newIDs.contains(id); i++) {
            id = newIDs.at(id);
            if (indicesByID.contains(id))
                return id;
        }

        return "";
    }

    // How often an ID was given another one since, until the one that a row has
    size_t Tables::CountRenames(const std::string& type, const std::string& id) {
        LoadTablesOnce();

        std::map<std::string, std::string> newIDs;
        for (const FoundTable& found : s_Data.Tables) {
            if (found.RowType == type)
                newIDs.insert(found.NewIDsByOldID.begin(), found.NewIDsByOldID.end());
        }

        size_t count = 0;
        for (auto renamed = newIDs.find(id); renamed != newIDs.end() && count < newIDs.size(); renamed = newIDs.find(renamed->second))
            count++;

        return count;
    }

    static std::string FindNewestID(const std::map<std::string, std::string>& newIDs, const std::unordered_map<std::string, size_t>& indicesByID, const std::string& id) {
        return indicesByID.contains(id) ? id : FollowRenames(newIDs, indicesByID, id);
    }

    // So a row is also found by the IDs it had before
    void Tables::AddOldIDs(const std::string& type, std::unordered_map<std::string, size_t>& indicesByID) {
        std::map<std::string, std::string> newIDs;
        std::vector<std::pair<std::string, std::string>> others;
        for (const FoundTable& found : s_Data.Tables) {
            if (found.RowType != type)
                continue;

            for (const auto& [oldID, newID] : found.NewIDsByOldID) {
                if (!newIDs.insert({ oldID, newID }).second)
                    others.push_back({ oldID, newID });
            }
        }

        for (const auto& [oldID, newID] : others) {
            const std::string& first = newIDs.at(oldID);
            if (FindNewestID(newIDs, indicesByID, first) != FindNewestID(newIDs, indicesByID, newID))
                LOG_ERR("[Tables] The %s %s is renamed to %s in one table and to %s in another. The first one is used\n", type.c_str(), oldID.c_str(), first.c_str(), newID.c_str());
        }

        std::map<std::string, size_t> indicesByOldID;
        for (const auto& [oldID, newID] : newIDs) {
            const std::string id = FollowRenames(newIDs, indicesByID, oldID);
            if (indicesByID.contains(oldID))
                LOG_ERR("[Tables] The %s %s is renamed to %s, but a row still has the old ID. That row is used\n", type.c_str(), oldID.c_str(), newID.c_str());
            else if (id.empty())
                LOG_ERR("[Tables] The %s %s is renamed to %s, but no row has that ID%s\n", type.c_str(), oldID.c_str(), newID.c_str(), SuggestClosest(newID, GetIDs(type)).c_str());
            else
                indicesByOldID[oldID] = indicesByID.at(id);
        }

        indicesByID.insert(indicesByOldID.begin(), indicesByOldID.end());
    }

    // False if the row can't be used, so not for a broken field
    bool Tables::LoadRow(const FoundRow& row, const std::function<void()>& load) {
        OtherFileScope otherFile;
        LoadedFieldScope place(row.Path, row.ID);
        ReportUnknownFieldsScope unknownFields;
        SkipBrokenFieldsScope brokenFields;

        try {
            load();
            return true;
        } catch (const YAML::Exception& error) {
            ReportBrokenValue(error);
            return false;
        } catch (const std::exception& error) {
            ReportBrokenValue(YAML::Exception(row.Fields.Mark(), error.what()));
            return false;
        }
    }

    // Not so if the type has no table, which is an error of its own
    static bool HasRows(const std::string& type, const std::string& structName) {
        return HasTableOf(type) && s_Data.StructsByRowType[type] == structName;
    }

    // Each ID once, because a game may ask in every frame
    void Tables::ReportUnknownID(const std::string& type, const std::string& structName, const std::string& id) {
        if (!HasRows(type, structName) || !s_Data.ReportedIDs.insert({ type, id }).second)
            return;

        if (id.empty()) {
            LOG_ERR("[Tables] A %s was asked for with an empty ID, so it has the defaults. IsEmpty tells if a RowRef has one\n", type.c_str());
            return;
        }

        LOG_ERR("[Tables] No %s has the ID \"%s\"%s\n", type.c_str(), id.c_str(), SuggestClosest(id, GetIDs(type)).c_str());
    }

    std::string Tables::ReadID(const YAML::Node& saved) {
        if (!IsMissing(saved) && !saved.IsScalar())
            throw YAML::RepresentationException(saved.Mark(), LogStr::NotAnID);

        return ReadText(saved);
    }

    // At each place that has it. When it is used, nothing is said again
    void Tables::ReportBrokenLink(const std::string& type, const std::string& structName, const YAML::Node& saved) {
        if (!HasRows(type, structName))
            return;

        const std::string id = ReadText(saved);
        const std::string place = s_LoadedField.empty() ? "" : s_LoadedField + ": ";
        s_Data.ReportedIDs.insert({ type, id });
        LOG_ERR("[Tables] %sNo %s has the ID \"%s\"%s%s\n", place.c_str(), type.c_str(), id.c_str(), DescribeLine(saved.Mark()).c_str(), SuggestClosest(id, GetIDs(type)).c_str());
    }

    // Only looks for the word, because loading every table can take longer than a frame has
    static bool IsInTableFiles(const std::string& type) {
        for (const AssetEntry& entry : AssetManager::GetAll()) {
            std::string text;
            const bool isTable = entry.Header.Type == DataTable::TypeName && LoadFile(AssetManager::GetAssetFolder() / std::filesystem::u8path(entry.Path), text);
            if (isTable && text.find(type) != std::string::npos)
                return true;
        }

        return false;
    }

    bool Tables::HasRowsOf(const std::string& type) {
        if (s_Data.IsLoaded)
            return HasTableOf(type);

        const auto [known, isNew] = s_Data.IsTypeInFiles.insert({ type, false });
        if (isNew)
            known->second = IsInTableFiles(type);
        if (!known->second)
            return false;

        LoadTablesOnce();
        return HasTableOf(type);
    }

    // Then a row that nobody finds may only have been left out. False as long as no table was needed
    bool Tables::HaveMistakes() {
        return s_Data.HaveMistakes;
    }

    // Whoever still has a row from before can read it until the scene ends
    void Tables::ReadAgain() {
        std::vector<Ref<void>> oldRows = std::move(s_Data.OldRows);
        for (const auto& [type, rows] : s_Data.RowsByType)
            oldRows.push_back(rows);

        s_Data = {};
        s_Data.OldRows = std::move(oldRows);
    }

    void Tables::ForgetOldRows() {
        s_Data.OldRows.clear();
    }

    void Tables::Forget() {
        s_Data = {};
    }
}
