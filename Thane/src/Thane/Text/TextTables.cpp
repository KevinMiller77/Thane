#include "TextTables.h"

#include <algorithm>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include <Asset/AssetManager.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "Languages.h"
#include "TextTable.h"

namespace Thane {
    LogStr( DidYouMean, ". Did you mean " );

    static constexpr size_t s_MainLanguage = 0;

    struct TextInAllLanguages {
        std::string Path;

        std::vector<std::optional<std::string>> WordsByLanguage;
        std::vector<bool> IsMissingReported;
        bool IsTwiceReported = false;
    };

    struct TextTablesData {
        std::unordered_map<std::string, TextInAllLanguages> Texts;
        std::unordered_map<std::string, TextInAllLanguages> UnknownTexts;

        bool IsLoaded = false;
    };

    static TextTablesData s_Data;

    static TextInAllLanguages MakeWithoutWords(const std::string& path) {
        const size_t languageCount = Languages::GetAll().size();
        return { path, std::vector<std::optional<std::string>>(languageCount), std::vector<bool>(languageCount) };
    }

    static void AddTable(const TextTable& table, const std::string& path) {
        std::set<std::string> unknownLanguages;

        for (const TranslatedText& text : table.GetTexts()) {
            const auto [added, isNew] = s_Data.Texts.insert({ text.ID, MakeWithoutWords(path) });
            if (!isNew) {
                LOG_ERR("[Text] %s is in %s and again in %s. The first one is used\n", text.ID.c_str(), added->second.Path.c_str(), path.c_str());
                continue;
            }

            for (const auto& [code, words] : text.Translations) {
                if (const std::optional<size_t> language = Languages::FindIndex(code))
                    added->second.WordsByLanguage[*language] = words;
                else if (unknownLanguages.insert(code).second)
                    LOG_WRN("[Text] %s has words in %s, which isn't a language of the project. Did you mean %s?\n", path.c_str(), code.c_str(), Languages::FindClosestCode(code).c_str());
            }
        }
    }

    static void LoadOnce() {
        if (s_Data.IsLoaded)
            return;

        s_Data.IsLoaded = true;
        for (const AssetEntry& entry : AssetManager::GetAll()) {
            if (entry.Header.Type != TextTable::TypeName)
                continue;

            if (const Ref<TextTable> table = std::dynamic_pointer_cast<TextTable>(AssetManager::Load(entry)))
                AddTable(*table, entry.Path);
        }
    }

    static TextInAllLanguages& FindOrAddUnknown(const std::string& id) {
        const auto known = s_Data.Texts.find(id);
        if (known != s_Data.Texts.end())
            return known->second;

        const auto unknown = s_Data.UnknownTexts.find(id);
        return unknown != s_Data.UnknownTexts.end() ? unknown->second : s_Data.UnknownTexts.insert({ id, MakeWithoutWords("") }).first->second;
    }

    static void ReportUnknownID(const std::string& id) {
        std::vector<std::string> ids;
        for (const auto& [known, text] : s_Data.Texts)
            ids.push_back(known);

        std::sort(ids.begin(), ids.end());
        const std::string closest = FindClosest(id, ids);
        const std::string hint = closest.empty() ? "" : LogStr::DidYouMean + closest + "?";
        LOG_ERR("[Text] No text table has the ID %s%s\n", id.c_str(), hint.c_str());
    }

    static void ReportMissingWords(const std::string& id, const std::string& path, bool hasMainWords) {
        const std::string& mainCode = Languages::GetAll()[s_MainLanguage].Code;

        if (hasMainWords)
            LOG_WRN("[Text] %s has no words in %s. Those in %s are shown\n", id.c_str(), Languages::GetCurrent().Code.c_str(), mainCode.c_str());
        else if (path.empty())
            ReportUnknownID(id);
        else
            LOG_ERR("[Text] %s in %s has no words in %s, the main language\n", id.c_str(), path.c_str(), mainCode.c_str());
    }

    static const std::string* GetWordsOrNull(const TextInAllLanguages& text, size_t language) {
        const std::optional<std::string>& words = text.WordsByLanguage[language];
        return words ? &*words : nullptr;
    }

    // Null if there are none, also not in the main language. The words beside an ID are in the main language
    const std::string* TextTables::FindWords(const std::string& id, const std::string& wordsBesideID) {
        LoadOnce();

        TextInAllLanguages& text = FindOrAddUnknown(id);
        const std::string* mainWords = GetWordsOrNull(text, s_MainLanguage);
        if (!wordsBesideID.empty()) {
            if (mainWords && !text.IsTwiceReported) {
                text.IsTwiceReported = true;
                LOG_WRN("[Text] %s has words in %s beside its ID and also in %s. Those beside the ID are used\n", id.c_str(), Languages::GetAll()[s_MainLanguage].Code.c_str(), text.Path.c_str());
            }

            mainWords = &wordsBesideID;
        }

        const size_t current = Languages::GetCurrentIndex();
        const std::string* words = current == s_MainLanguage ? mainWords : GetWordsOrNull(text, current);
        if (words)
            return words;

        const size_t missing = mainWords ? current : s_MainLanguage;
        if (!text.IsMissingReported[missing]) {
            text.IsMissingReported[missing] = true;
            ReportMissingWords(id, text.Path, mainWords != nullptr);
        }

        return mainWords;
    }

    void TextTables::Forget() {
        s_Data = {};
    }
}
