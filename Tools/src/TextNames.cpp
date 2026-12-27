#include "TextNames.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

#include <Asset/AssetFile.h>
#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogue.h>
#include <Text/TextTable.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

#include "ProjectTexts.h"

namespace Thane {
    Str( Data );
    Str( ID   );
    Str( Text );

    static constexpr char s_StartOfFields[] = "{ ID: ";
    static constexpr char s_StartOfWords[] = ", Text: ";
    static constexpr char s_StartOfID[] = "ID: ";
    static constexpr char s_Digits[] = "0123456789";
    static constexpr size_t s_MostDigits = 9;
    static constexpr char s_InPlainID[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-";

    struct NewID {
        FoundText Text;
        std::string ID;
        size_t Start = 0;
    };

    static std::set<std::string> FindUsedIDs(const ProjectTexts& project) {
        std::set<std::string> ids = project.IDsInFields;
        for (const FoundText& text : project.Found)
            ids.insert(text.ID);

        for (const LoadedTextTable& table : project.Tables) {
            for (const TranslatedText& text : table.Table->GetTexts())
                ids.insert(text.ID);
        }

        return ids;
    }

    // After the highest one there is, also if it is only left in a table. Otherwise a new line would get the translation of an old one
    static int FindFirstFreeNumber(const std::set<std::string>& usedIDs, const std::string& start) {
        int number = 1;
        for (auto id = usedIDs.lower_bound(start); id != usedIDs.end() && id->starts_with(start); ++id) {
            const std::string end = id->substr(start.size());
            const bool isNumber = !end.empty() && end.size() <= s_MostDigits && end.find_first_not_of(s_Digits) == std::string::npos;
            if (isNumber)
                number = std::max(number, std::stoi(end) + 1);
        }

        return number;
    }

    static size_t FindPlace(const std::string& contents, const YAML::Mark& mark) {
        size_t lineStart = 0;
        for (int line = 0; line < mark.line && lineStart < contents.size(); line++)
            lineStart = std::min(contents.find('\n', lineStart), contents.size() - 1) + 1;

        return std::min(lineStart + mark.column, contents.size());
    }

    static std::string Quote(const std::string& words) {
        YAML::Emitter quoted;
        quoted << YAML::DoubleQuoted << words;
        return quoted.c_str();
    }

    // False if the words stand there in another way, such as over several lines without quotes
    static bool WriteID(std::string& contents, const NewID& named) {
        const std::string id = named.ID.find_first_not_of(s_InPlainID) == std::string::npos ? named.ID : Quote(named.ID);
        const size_t start = named.Start;
        if (start >= contents.size())
            return false;

        if (named.Text.Saved.IsMap() && contents[start] == '{') {
            contents.replace(start, 1, s_StartOfFields + id + ",");
            return true;
        }

        if (named.Text.Saved.IsMap()) {
            const char* lineEnd = contents.find("\r\n") != std::string::npos ? "\r\n" : "\n";
            contents.insert(start, s_StartOfID + id + lineEnd + std::string(named.Text.Saved.Mark().column, ' '));
            return true;
        }

        const bool isQuoted = contents[start] == '"' || contents[start] == '\'';
        const bool isAsRead = contents.compare(start, named.Text.Words.size(), named.Text.Words) == 0;
        const size_t end = isQuoted ? FindEndOfQuoted(contents, start) : isAsRead ? start + named.Text.Words.size() : std::string::npos;
        if (end == std::string::npos)
            return false;

        const std::string words = isQuoted ? contents.substr(start, end - start) : Quote(named.Text.Words);
        contents.replace(start, end - start, s_StartOfFields + id + s_StartOfWords + words + " }");

        return true;
    }

    static bool AreSame(const YAML::Node& one, const YAML::Node& other) {
        if (one.Type() != other.Type() || one.size() != other.size())
            return false;
        if (one.IsScalar())
            return one.Scalar() == other.Scalar();

        return std::equal(one.begin(), one.end(), other.begin(), other.end(), [&](const auto& item, const auto& otherItem) {
            return one.IsMap() ? AreSame(item.first, otherItem.first) && AreSame(item.second, otherItem.second) : AreSame(item, otherItem);
        });
    }

    static YAML::Node MakeFields(const NewID& named) {
        YAML::Node fields(YAML::NodeType::Map);
        fields[Str::ID] = named.ID;
        if (named.Text.Saved.IsScalar())
            fields[Str::Text] = named.Text.Words;

        for (const auto& entry : named.Text.Saved.IsMap() ? named.Text.Saved : YAML::Node())
            fields[entry.first] = entry.second;

        return fields;
    }

    // Reads what would be written. Nothing but the new IDs may be different
    static bool IsRight(const std::string& contents, const YAML::Node& before, const std::vector<NewID>& named) {
        for (const NewID& text : named) {
            YAML::Node saved = text.Text.Saved;
            saved = MakeFields(text);
        }

        try {
            return AreSame(YAML::Load(contents), before);
        } catch (const YAML::Exception&) {
            return false;
        }
    }

    static std::vector<NewID> FindNewIDs(const AssetEntry& dialogue, const YAML::Node& data, const std::string& contents, std::set<std::string>& usedIDs) {
        std::vector<NewID> named;
        for (const FoundText& text : FindTexts(dialogue, data)) {
            const size_t start = FindPlace(contents, text.Saved.Mark());
            const bool isKnown = std::any_of(named.begin(), named.end(), [&](const NewID& other) { return other.Start == start; });
            if (!text.ID.empty() || text.Words.empty() || isKnown)
                continue;

            const std::string beginning = dialogue.Header.CodeName + "." + text.Part + ".";
            const std::string id = beginning + std::to_string(FindFirstFreeNumber(usedIDs, beginning));
            usedIDs.insert(id);
            named.push_back({ text, id, start });
        }

        return named;
    }

    // So the places of those before stay right. They are only pointers, because sorting nodes of YAML would write one into the other
    static std::vector<const NewID*> SortFromTheEnd(const std::vector<NewID>& named) {
        std::vector<const NewID*> sorted;
        for (const NewID& text : named)
            sorted.push_back(&text);

        std::sort(sorted.begin(), sorted.end(), [](const NewID* one, const NewID* other) { return one->Start > other->Start; });
        return sorted;
    }

    static bool NameTextsOf(const AssetEntry& dialogue, const std::filesystem::path& file, std::set<std::string>& usedIDs, size_t& count) {
        std::string contents;
        YAML::Node data;
        if (!AssetFile::ReadData(file, data) || !LoadFile(file, contents))
            return false;

        const Ref<Dialogue> loaded = AssetFile::Load<Dialogue>(file);
        if (!loaded || loaded->AnalyzeForMistakes()) {
            LOG_ERR("[Texts] %s has mistakes, so nothing in this file gets an ID. Correct them first\n", dialogue.Path.c_str());
            return false;
        }

        YAML::Node all = YAML::Load(contents);
        const std::vector<NewID> named = FindNewIDs(dialogue, all[Str::Data], contents, usedIDs);
        if (named.empty())
            return true;
        if (dialogue.Header.CodeName.empty()) {
            LOG_ERR("[Texts] %s needs a CodeName first, because its IDs begin with it\n", dialogue.Path.c_str());
            return false;
        }

        for (const NewID* text : SortFromTheEnd(named)) {
            if (!WriteID(contents, *text)) {
                LOG_ERR("[Texts] %s, line %d: these words need quotes around them before they can get an ID. Nothing in this file is changed\n", dialogue.Path.c_str(), GetLineInFile(text->Text.Saved));
                return false;
            }
        }

        if (!IsRight(contents, all, named)) {
            LOG_ERR("[Texts] %s couldn't be changed without breaking it, so nothing in it is. Put quotes around the words of its lines\n", dialogue.Path.c_str());
            return false;
        }

        if (!SaveFile(file, contents))
            return false;

        count += named.size();
        printf("%zu in %s\n", named.size(), dialogue.Path.c_str());

        return true;
    }

    // The file is changed as a text and not saved as an asset, so its comments and its lines stay as they are.
    // Nothing is changed while a table can't be read as a whole. Its IDs would be given a second time
    bool NameTexts(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder) {
        const ProjectTexts project = LoadProjectTexts(assets, folder);
        for (const std::string& path : project.UnreadTables)
            LOG_ERR("[Texts] The IDs in %s aren't all known, so no line gets a new one. Correct that file first. If it is a copy, delete it, or give it its own ID with thane copy\n", path.c_str());
        if (!project.UnreadTables.empty())
            return false;

        for (const std::string& path : project.UnreadOthers)
            LOG_ERR("[Texts] %s can't be read, so nothing in it gets an ID. Correct that file first. If it is a copy, delete it, or give it its own ID with thane copy\n", path.c_str());

        size_t count = 0;
        bool isRight = project.UnreadOthers.empty();
        std::set<std::string> usedIDs = FindUsedIDs(project);
        for (const AssetEntry& asset : assets) {
            if (asset.Header.Type == Dialogue::TypeName)
                isRight &= NameTextsOf(asset, folder / std::filesystem::u8path(asset.Path), usedIDs, count);
        }

        printf("Texts with a new ID: %zu\n", count);

        return isRight;
    }
}
