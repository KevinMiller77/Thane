#include "Translating.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>

#include <Asset/AssetFile.h>
#include <Core/ThaneCommon.h>
#include <Text/TextTable.h>
#include <Utils/EnumNames.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "ProjectTexts.h"
#include "Spreadsheet.h"

namespace Thane {
    Str( ID   );
    Str( Form );
    Str( Note );

    struct TableToTranslate {
        std::string Path;
        Ref<TextTable> Table;
        std::vector<TranslatedText> Texts;
    };

    struct LoadedTexts {
        std::vector<TableToTranslate> Tables;
        std::vector<FoundText> BesideIDs;
    };

    struct TextToTranslate {
        TranslatedText Text;
        std::string WordsBesideID;
    };

    struct TranslatedRow {
        std::string ID;
        std::string Form;
        std::string Note;

        std::string MainWords;
        std::string Words;
    };

    static bool IsSameCode(const std::string& one, const std::string& other) {
        return ToLowercase(one) == ToLowercase(other);
    }

    // As the project writes it. Nothing if it can't be translated into that
    static std::optional<std::string> FindCode(const std::vector<Language>& languages, const std::string& code) {
        std::vector<std::string> codes;
        for (const Language& language : languages)
            codes.push_back(language.Code);

        const auto found = std::find_if(codes.begin(), codes.end(), [&](const std::string& known) { return IsSameCode(known, code); });
        if (found == codes.end()) {
            LOG_ERR("[Texts] %s isn't a language of the project%s\n", code.c_str(), codes.empty() ? ". Its file has no Languages yet" : SuggestClosest(code, codes).c_str());
            return std::nullopt;
        }

        if (found == codes.begin()) {
            LOG_ERR("[Texts] %s is the main language, and all others are translated from it\n", found->c_str());
            return std::nullopt;
        }

        return *found;
    }

    static Translation* FindTranslation(TranslatedText& text, const std::string& code) {
        const auto found = std::find_if(text.Translations.begin(), text.Translations.end(), [&](const Translation& translation) { return IsSameCode(translation.LanguageCode, code); });
        return found != text.Translations.end() ? &*found : nullptr;
    }

    // Nothing if a file can't be read as a whole. A spreadsheet without its texts would look complete
    static std::optional<LoadedTexts> LoadTexts(const TranslatedProject& project) {
        const ProjectTexts texts = LoadProjectTexts(project.Assets, project.Folder);
        std::vector<std::string> unread = texts.UnreadTables;
        unread.insert(unread.end(), texts.UnreadOthers.begin(), texts.UnreadOthers.end());
        for (const std::string& path : unread)
            LOG_ERR("[Texts] Correct %s first. If it is a copy, delete it, or give it its own ID with thane copy. Without all of its texts nothing is written or read\n", path.c_str());
        if (!unread.empty())
            return std::nullopt;

        LoadedTexts loaded { {}, texts.Found };
        for (const LoadedTextTable& table : texts.Tables)
            loaded.Tables.push_back({ table.Path, table.Table, table.Table->GetTexts() });

        return loaded;
    }

    // Each ID once: first those of the tables, then those that only stand beside words
    static std::vector<TextToTranslate> FindTextsToTranslate(LoadedTexts& loaded) {
        std::vector<TextToTranslate> texts;
        std::map<std::string, size_t> placesByID;
        const auto findOrAdd = [&](const TranslatedText& text) -> TextToTranslate& {
            const auto [place, isNew] = placesByID.insert({ text.ID, texts.size() });
            if (isNew)
                texts.push_back({ text });

            return texts[place->second];
        };

        for (TableToTranslate& table : loaded.Tables) {
            for (const TranslatedText& text : table.Texts)
                findOrAdd(text);
        }

        for (const FoundText& found : loaded.BesideIDs) {
            if (found.ID.empty() || found.Words.empty())
                continue;

            TextToTranslate& text = findOrAdd({ found.ID });
            if (text.WordsBesideID.empty())
                text.WordsBesideID = found.Words;
        }

        return texts;
    }

    static std::string GetWords(const Translation* translation, PluralForm form) {
        if (!translation)
            return "";

        const auto found = translation->WordsByForm.find(form);
        return found != translation->WordsByForm.end() ? found->second : form == PluralForm::Other ? translation->Words : "";
    }

    // One for each form that a number takes in that language, which can be more or fewer than in the main one
    static std::vector<TranslatedRow> MakeRows(TextToTranslate& text, const std::string& mainCode, const std::string& code) {
        const Translation* main = FindTranslation(text.Text, mainCode);
        const Translation* translated = FindTranslation(text.Text, code);
        const auto& all = text.Text.Translations;
        const bool hasForms = !text.Text.Count.empty() || std::any_of(all.begin(), all.end(), [](const Translation& translation) { return !translation.WordsByForm.empty(); });

        std::vector<TranslatedRow> rows;
        for (const PluralForm form : hasForms ? PluralRules::GetForms(code) : std::vector<PluralForm> { PluralForm::Other }) {
            const std::string inTable = GetWords(main, form).empty() ? GetWords(main, PluralForm::Other) : GetWords(main, form);
            const std::string& mainWords = text.WordsBesideID.empty() ? inTable : text.WordsBesideID;
            rows.push_back({ text.Text.ID, hasForms ? GetEnumNames<PluralForm>().at(form) : "", text.Text.Note, mainWords, GetWords(translated, form) });
        }

        return rows;
    }

    bool WriteTranslation(const TranslatedProject& project, const std::string& typedCode, const std::filesystem::path& file) {
        const std::optional<std::string> code = FindCode(project.Languages, typedCode);
        std::error_code error;
        if (code && std::filesystem::exists(file, error)) {
            LOG_ERR("[Texts] %s is there already, and a translation in it would be gone. Read it with thane texts read and then delete it, or take another name\n", file.u8string().c_str());
            return false;
        }

        std::optional<LoadedTexts> loaded = code ? LoadTexts(project) : std::nullopt;
        if (!loaded)
            return false;

        const std::string& mainCode = project.Languages.front().Code;
        SpreadsheetRows cells = { { Str::ID, Str::Form, Str::Note, mainCode, *code } };
        for (TextToTranslate& text : FindTextsToTranslate(*loaded)) {
            for (const TranslatedRow& row : MakeRows(text, mainCode, *code))
                cells.push_back({ row.ID, row.Form, row.Note, row.MainWords, row.Words });
        }

        if (!SaveFile(file, WriteSpreadsheet(cells)))
            return false;

        printf("%s has %zu rows to translate into %s\n", file.u8string().c_str(), cells.size() - 1, code->c_str());
        const size_t withoutID = std::count_if(loaded->BesideIDs.begin(), loaded->BesideIDs.end(), [](const FoundText& text) { return !text.Part.empty() && text.ID.empty() && !text.Words.empty(); });
        if (withoutID > 0)
            LOG_WRN("[Texts] Lines of dialogues without an ID, which aren't in it: %zu. thane texts name gives them one\n", withoutID);

        return true;
    }
}
