#include "Tables.h"

#include <map>
#include <set>
#include <stdexcept>

#include <Asset/AssetManager.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    LogStr( EndlessLoop, " asks for a row of its own type while it is made, which would never end. Ask in its Load or later" );

    struct FoundTable {
        std::string Path;
        std::string RowType;
        std::vector<SavedRow> Rows;
    };

    struct TablesData {
        std::vector<FoundTable> Tables;
        bool IsLoaded = false;

        std::unordered_map<std::type_index, Ref<void>> RowsByType;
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

            if (const Ref<DataTable> table = std::dynamic_pointer_cast<DataTable>(AssetManager::Load(entry)))
                s_Data.Tables.push_back({ entry.Path, table->GetRowType(), table->GetRows() });
        }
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
    std::vector<Tables::FoundRow> Tables::FindRows(const std::string& type) {
        LoadTablesOnce();

        std::vector<FoundRow> rows;
        std::map<std::string, std::string> pathsByID;
        for (const FoundTable& found : s_Data.Tables) {
            if (found.RowType != type)
                continue;

            for (const SavedRow& row : found.Rows) {
                const auto [first, isNew] = pathsByID.insert({ row.ID, found.Path });
                if (isNew)
                    rows.push_back({ row.ID, found.Path, row.GetFields() });
                else
                    LOG_ERR("[Tables] %s is in %s and again in %s. The first one is used\n", row.ID.c_str(), first->second.c_str(), found.Path.c_str());
            }
        }

        return rows;
    }

    // False if the row can't be used, so not for a broken field
    bool Tables::LoadRow(const FoundRow& row, const std::function<void()>& load) {
        OtherFileScope otherFile;
        LoadedFieldScope place(row.Path, row.ID);
        SkipBrokenFieldsScope brokenFields;

        try {
            load();
            return true;
        } catch (const YAML::Exception& error) {
            ReportBrokenValue(error);
            return false;
        }
    }

    void Tables::Forget() {
        s_Data = {};
    }
}
