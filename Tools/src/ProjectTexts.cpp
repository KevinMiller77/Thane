#include "ProjectTexts.h"

#include <algorithm>
#include <functional>

#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogue.h>
#include <Scene/SceneAsset.h>
#include <Tables/DataTable.h>
#include <Utils/FileIO.h>
#include <Utils/TextYAML.h>

#include "SceneComponents.h"

namespace Thane {
    Str( Parts   );
    Str( By      );
    Str( Say     );
    Str( Reason  );
    Str( Answers );
    Str( Then    );
    Str( Else    );
    Str( OneOf   );

    Str( Entities );
    Str( Text     );
    Str( ID       );
    Str( Values   );

    static constexpr const char* s_WordsWithSteps[] = { Str::Answers, Str::Then, Str::Else, Str::OneOf };
    static constexpr char s_StartOfType[] = "Type: ";

    using VisitNode = std::function<void(const YAML::Node&)>;
    using VisitLine = std::function<void(const YAML::Node& words, const std::string& speaker)>;

    static std::vector<YAML::Node> s_OpenNodes;

    // With & and * a file can put a step or a text into itself
    static void VisitOnce(const YAML::Node& node, const VisitNode& visit) {
        const bool isInItself = std::any_of(s_OpenNodes.begin(), s_OpenNodes.end(), [&](const YAML::Node& open) { return open.is(node); });
        if (isInItself)
            return;

        s_OpenNodes.push_back(node);
        visit(node);
        s_OpenNodes.pop_back();
    }

    // A text can be a value of another one. A plain word there isn't one
    static void VisitTexts(const YAML::Node& text, const VisitNode& visit) {
        VisitOnce(text, [&](const YAML::Node& open) {
            visit(open);

            const YAML::Node values = open.IsMap() ? open[Str::Values] : YAML::Node();
            if (!values || !values.IsMap())
                return;

            for (const auto& value : values) {
                if (value.second.IsMap())
                    VisitTexts(value.second, visit);
            }
        });
    }

    // An answer has no speaker, because the player says it
    static void VisitSteps(const YAML::Node& steps, const VisitLine& visit) {
        VisitOnce(steps, [&](const YAML::Node& open) {
            if (open.IsSequence()) {
                for (const YAML::Node& step : open)
                    VisitSteps(step, visit);
            }

            if (!open.IsMap())
                return;

            const std::string speaker = ReadText(open[Str::By]);
            for (const auto& entry : open) {
                const std::string word = ReadText(entry.first);
                const bool isText = word == Str::Say || word == Str::Reason;
                if (isText && !IsMissing(entry.second))
                    VisitTexts(entry.second, [&](const YAML::Node& text) { visit(text, speaker); });
                else if (std::find(std::begin(s_WordsWithSteps), std::end(s_WordsWithSteps), word) != std::end(s_WordsWithSteps))
                    VisitSteps(entry.second, visit);
            }
        });
    }

    // Behind the closing quote. Nothing if there is none
    size_t FindEndOfQuoted(const std::string& contents, size_t start) {
        const char quote = contents[start];
        for (size_t i = start + 1; i < contents.size(); i++) {
            const bool isDoubled = quote == '\'' && contents.compare(i, 2, "''") == 0;
            if (isDoubled || (quote == '"' && contents[i] == '\\'))
                i++;
            else if (contents[i] == quote)
                return i + 1;
        }

        return std::string::npos;
    }

    static bool IsTextWithID(const YAML::Node& node) {
        const auto isTextWord = [](const auto& entry) {
            const std::string word = ReadText(entry.first);
            return word == Str::ID || word == Str::Text || word == Str::Values;
        };

        return node.IsMap() && node[Str::ID] && node[Str::Text] && std::all_of(node.begin(), node.end(), isTextWord);
    }

    // What the fields of a row, or of a component of the game, are is only known to the game. But what has an ID and a Text and nothing strange is a text
    static void VisitTextsInRows(const YAML::Node& node, const VisitNode& visit) {
        if (IsTextWithID(node)) {
            VisitTexts(node, visit);
            return;
        }

        VisitOnce(node, [&](const YAML::Node& open) {
            for (const auto& item : open)
                VisitTextsInRows(open.IsMap() ? item.second : item, visit);
        });
    }

    // Text tables aside, which have them in all languages
    static bool CanHaveTexts(const AssetEntry& asset) {
        const std::string& type = asset.Header.Type;
        return type == SceneAsset::TypeName || type == DataTable::TypeName || type == Dialogue::TypeName;
    }

    std::vector<FoundText> FindTexts(const AssetEntry& asset, const YAML::Node& data) {
        std::vector<FoundText> texts;
        if (!data.IsMap())
            return texts;

        std::string part;
        const VisitLine addLine = [&](const YAML::Node& text, const std::string& speaker) {
            const bool hasFields = text.IsMap();
            texts.push_back({ asset.Path, part, speaker, hasFields ? ReadText(text[Str::ID]) : "", ReadText(hasFields ? text[Str::Text] : text), text });
        };

        const VisitNode add = [&](const YAML::Node& text) { addLine(text, ""); };
        if (asset.Header.Type == SceneAsset::TypeName) {
            VisitComponents(data[Str::Entities], Str::Text, [&](const YAML::Node& component) {
                if (component.IsMap() && component[Str::Text])
                    VisitTexts(component[Str::Text], add);
            });
            if (const YAML::Node entities = data[Str::Entities])
                VisitTextsInRows(entities, add);
        }

        if (asset.Header.Type == DataTable::TypeName)
            VisitTextsInRows(data, add);

        if (asset.Header.Type == Dialogue::TypeName && data[Str::Parts] && data[Str::Parts].IsMap()) {
            for (const auto& entry : data[Str::Parts]) {
                part = ReadText(entry.first);
                VisitSteps(entry.second, addLine);
            }
        }

        return texts;
    }

    // Of a row or a component of the game. Only the game knows if such a field is a text
    static void AddIDsInFields(const YAML::Node& node, std::set<std::string>& ids) {
        VisitOnce(node, [&](const YAML::Node& open) {
            if (open.IsMap() && open[Str::ID] && open[Str::ID].IsScalar())
                ids.insert(open[Str::ID].Scalar());

            for (const auto& item : open)
                AddIDsInFields(open.IsMap() ? item.second : item, ids);
        });
    }

    // Files that the asset list left out, such as a copy or one whose first lines are broken. So the type is only looked for in the contents
    static void AddLeftOut(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder, ProjectTexts& texts) {
        std::error_code error;
        if (!std::filesystem::exists(folder, error))
            return;

        std::set<std::string> listed;
        for (const AssetEntry& asset : assets)
            listed.insert(asset.Path);

        for (const std::filesystem::path& file : ListVisibleFiles(folder)) {
            const std::string path = file.lexically_relative(folder).generic_u8string();
            if (listed.contains(path) || !AssetFile::HasExtension(file) || std::filesystem::is_symlink(file, error))
                continue;

            std::string contents;
            const bool isLoaded = LoadFile(file, contents);
            const auto canBe = [&](const char* type) { return !isLoaded || contents.find(s_StartOfType + std::string(type)) != std::string::npos; };
            if (canBe(TextTable::TypeName))
                texts.UnreadTables.push_back(path);
            else if (canBe(SceneAsset::TypeName) || canBe(DataTable::TypeName) || canBe(Dialogue::TypeName))
                texts.UnreadOthers.push_back(path);
        }
    }

    // A table with a mistake counts as unread too, because a text that stands in the file can be missing in it
    ProjectTexts LoadProjectTexts(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder) {
        ProjectTexts texts;
        for (const AssetEntry& asset : assets) {
            const std::filesystem::path file = folder / std::filesystem::u8path(asset.Path);
            if (asset.Header.Type == TextTable::TypeName) {
                const Ref<TextTable> table = AssetFile::Load<TextTable>(file);
                if (table)
                    texts.Tables.push_back({ asset.Path, table });
                if (!table || table->AnalyzeForMistakes())
                    texts.UnreadTables.push_back(asset.Path);
            }

            if (!CanHaveTexts(asset))
                continue;

            YAML::Node data;
            if (!AssetFile::ReadData(file, data)) {
                texts.UnreadOthers.push_back(asset.Path);
                continue;
            }

            const std::vector<FoundText> found = FindTexts(asset, data);
            texts.Found.insert(texts.Found.end(), found.begin(), found.end());
            if (asset.Header.Type != Dialogue::TypeName)
                AddIDsInFields(data, texts.IDsInFields);
        }

        AddLeftOut(assets, folder, texts);

        return texts;
    }
}
