#include "TextTables.h"

#include <algorithm>
#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include <Asset/AssetManager.h>
#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "Languages.h"
#include "TextTable.h"

namespace Thane {
    static constexpr size_t s_MainLanguage = 0;

    struct TextInAllLanguages {
        std::string Path;
        std::string Count;

        std::vector<std::optional<Translation>> WordsByLanguage;
        std::vector<bool> IsMissingReported;
        bool IsTwiceReported = false;
    };

    struct TextTablesData {
        std::unordered_map<std::string, TextInAllLanguages> Texts;
        std::unordered_map<std::string, TextInAllLanguages> UnknownTexts;

        bool IsLoaded = false;
    };

    static TextTablesData s_Data;
    static uint64_t s_Revision = 0;

    static TextInAllLanguages MakeWithoutWords(const std::string& path, const std::string& count = "") {
        const size_t languageCount = Languages::GetAll().size();
        return { path, count, std::vector<std::optional<Translation>>(languageCount), std::vector<bool>(languageCount) };
    }

    // Such as Zero in English, where 0 takes Other
    static void WarnAboutUnusedForms(const Translation& translation, const std::string& id, const std::string& path) {
        const std::vector<PluralForm>& used = PluralRules::GetForms(translation.LanguageCode);
        for (const auto& [form, words] : translation.WordsByForm) {
            if (std::find(used.begin(), used.end(), form) == used.end())
                LOG_WRN("[Text] %s in %s has %s in %s, but no number takes that form there\n", id.c_str(), path.c_str(), GetEnumNames<PluralForm>().at(form).c_str(), translation.LanguageCode.c_str());
        }
    }

    static void AddTable(const TextTable& table, const std::string& path) {
        std::set<std::string> unknownLanguages;

        for (const TranslatedText& text : table.GetTexts()) {
            const auto [added, isNew] = s_Data.Texts.insert({ text.ID, MakeWithoutWords(path, text.Count) });
            if (!isNew) {
                LOG_ERR("[Text] %s is in %s and again in %s. The first one is used\n", text.ID.c_str(), added->second.Path.c_str(), path.c_str());
                continue;
            }

            for (const Translation& translation : text.Translations) {
                const std::string& code = translation.LanguageCode;
                if (const std::optional<size_t> language = Languages::FindIndex(code)) {
                    added->second.WordsByLanguage[*language] = translation;
                    WarnAboutUnusedForms(translation, text.ID, path);
                } else if (unknownLanguages.insert(code).second) {
                    LOG_WRN("[Text] %s has words in %s, which isn't a language of the project. Did you mean %s?\n", path.c_str(), code.c_str(), Languages::FindClosestCode(code).c_str());
                }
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
        LOG_ERR("[Text] No text table has the ID %s%s\n", id.c_str(), SuggestClosest(id, ids).c_str());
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

    static FoundWords FindInTable(const TextInAllLanguages& text, size_t language) {
        const std::optional<Translation>& found = text.WordsByLanguage[language];
        return found ? FoundWords { &found->Words, &*found, &text.Count } : FoundWords();
    }

    // Without words if there are none, also not in the main language. Those beside an ID are in the main language
    FoundWords TextTables::FindWords(const std::string& id, const std::string& wordsBesideID) {
        LoadOnce();

        TextInAllLanguages& text = FindOrAddUnknown(id);
        FoundWords mainWords = FindInTable(text, s_MainLanguage);
        if (!wordsBesideID.empty()) {
            if (mainWords.Words && !text.IsTwiceReported) {
                text.IsTwiceReported = true;
                LOG_WRN("[Text] %s has words in %s beside its ID and also in %s. Those beside the ID are used\n", id.c_str(), Languages::GetAll()[s_MainLanguage].Code.c_str(), text.Path.c_str());
            }

            mainWords = { &wordsBesideID };
        }

        const size_t current = Languages::GetCurrentIndex();
        const FoundWords found = current == s_MainLanguage ? mainWords : FindInTable(text, current);
        if (found.Words)
            return found;

        const size_t missing = mainWords.Words ? current : s_MainLanguage;
        if (!text.IsMissingReported[missing]) {
            text.IsMissingReported[missing] = true;
            ReportMissingWords(id, text.Path, mainWords.Words != nullptr);
        }

        return mainWords;
    }

    // With those of every form
    WordsInAllLanguages TextTables::GetWordsInAllLanguages(const std::string& id) {
        LoadOnce();

        WordsInAllLanguages all;
        const auto known = s_Data.Texts.find(id);
        if (known == s_Data.Texts.end())
            return all;

        all.Count = known->second.Count;
        for (const std::optional<Translation>& translation : known->second.WordsByLanguage) {
            if (!translation)
                continue;

            all.Words.push_back(translation->Words);
            for (const auto& [form, words] : translation->WordsByForm)
                all.Words.push_back(words);
        }

        return all;
    }

    void TextTables::Forget() {
        s_Data = {};
        s_Revision++;
    }

    // Another number each time the tables are read again. Who keeps words asks for them again then
    uint64_t TextTables::GetRevision() {
        return s_Revision;
    }
}
