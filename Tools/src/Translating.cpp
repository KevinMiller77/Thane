#include "Translating.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <utility>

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

    static constexpr char s_TextFolder[] = "texts/";
    static constexpr char s_NewTableName[] = "Translated";
    static constexpr char s_NotAvailable[] = "#N/A";
    static constexpr char s_NotAvailableInGerman[] = "#NV";
    static constexpr char s_BeforeValue[] = "\n:,-[{?";

    struct TableToTranslate {
        std::string Path;
        Ref<TextTable> Table;
        std::vector<TranslatedText> Texts;
        bool HasChanged = false;
    };

    struct LoadedTexts {
        std::vector<TableToTranslate> Tables;
        std::vector<FoundText> Used;
    };

    struct TextToTranslate {
        TranslatedText Text;
        std::string WordsBesideID;
        TableToTranslate* Table = nullptr;
    };

    struct TranslatedRow {
        std::string ID;
        std::string Form;
        std::string Note;

        std::string MainWords;
        std::string Words;
    };

    struct SheetToRead {
        std::vector<TranslatedRow> Rows;
        std::set<std::string> IDs;

        size_t LeftOut = 0;
    };

    struct KnownRow {
        TranslatedRow Row;
        TableToTranslate* Table = nullptr;

        bool IsTranslated = false;
    };

    using KnownRows = std::map<std::pair<std::string, std::string>, KnownRow>;

    static std::string Describe(const TranslatedRow& row) {
        return row.Form.empty() ? row.ID : row.ID + " (" + row.Form + ")";
    }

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

    // Each ID once: first those of the tables, then those that only stand beside words. Without a note, who says it is one
    static std::vector<TextToTranslate> FindTextsToTranslate(LoadedTexts& loaded) {
        std::vector<TextToTranslate> texts;
        std::map<std::string, size_t> placesByID;
        const auto findOrAdd = [&](const TranslatedText& text, TableToTranslate* table) -> TextToTranslate& {
            const auto [place, isNew] = placesByID.insert({ text.ID, texts.size() });
            if (isNew)
                texts.push_back({ text, "", table });

            return texts[place->second];
        };

        for (TableToTranslate& table : loaded.Tables) {
            for (const TranslatedText& text : table.Texts)
                findOrAdd(text, &table);
        }

        for (const FoundText& found : loaded.Used) {
            const bool isInTable = placesByID.contains(found.ID);
            if (found.ID.empty() || (found.Words.empty() && !isInTable))
                continue;

            TextToTranslate& text = findOrAdd({ found.ID }, nullptr);
            if (text.Text.Note.empty())
                text.Text.Note = found.Speaker;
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
        const size_t withoutID = std::count_if(loaded->Used.begin(), loaded->Used.end(), [](const FoundText& text) { return !text.Part.empty() && text.ID.empty() && !text.Words.empty(); });
        if (withoutID > 0)
            LOG_WRN("[Texts] Lines of dialogues without an ID, which aren't in it: %zu. thane texts name gives them one\n", withoutID);

        return true;
    }

    // Such as #NAME? or, in German, #WERT!. Not if the project has such a sign in the main language too. In the spreadsheet both cells can be broken
    static bool IsErrorOfExcel(const std::string& words, const std::string& mainWordsOfProject) {
        const bool hasOtherSigns = std::any_of(words.begin(), words.end(), [](char letter) { return letter == ' ' || (letter >= 'a' && letter <= 'z'); });
        const bool endsAsError = words.ends_with('!') || words.ends_with('?') || words == s_NotAvailable || words == s_NotAvailableInGerman;
        return words.starts_with('#') && endsAsError && !hasOtherSigns && !mainWordsOfProject.starts_with('#');
    }

    // Those of the spreadsheet itself are found exactly, because id is also the code of Indonesian
    static size_t FindColumn(const std::vector<std::string>& names, const std::string& wanted) {
        const auto isOwn = [](const std::string& name) { return name == Str::ID || name == Str::Form || name == Str::Note; };
        const auto found = std::find_if(names.begin(), names.end(), [&](const std::string& name) { return isOwn(wanted) || isOwn(name) ? name == wanted : IsSameCode(name, wanted); });

        return found - names.begin();
    }

    // By the names of the columns, because a translator can move them. Without words in the cell nothing is changed.
    // Excel leaves out empty cells at the end of some rows. Only a last row without a line end can be cut off
    static std::optional<SheetToRead> ReadRows(const std::filesystem::path& file, const std::string& mainCode, const std::string& code) {
        std::string contents;
        if (!LoadFile(file, contents))
            return std::nullopt;

        const std::optional<SpreadsheetRows> cells = ReadSpreadsheet(contents);
        if (!cells)
            return std::nullopt;

        const std::vector<std::string> names = cells->empty() ? std::vector<std::string>() : cells->front();
        const size_t id = FindColumn(names, Str::ID), form = FindColumn(names, Str::Form), main = FindColumn(names, mainCode), words = FindColumn(names, code);
        if (std::max({ id, form, main, words }) >= names.size()) {
            LOG_ERR("[Texts] %s needs the columns %s, %s, %s and %s, with these names in the first row\n", file.u8string().c_str(), Str::ID, Str::Form, mainCode.c_str(), code.c_str());
            return std::nullopt;
        }

        SheetToRead sheet;
        std::map<std::pair<std::string, std::string>, std::string> wordsByRow;
        for (size_t i = 1; i < cells->size(); i++) {
            std::vector<std::string> cellsOfRow = (*cells)[i];
            const bool isEmpty = std::all_of(cellsOfRow.begin(), cellsOfRow.end(), [](const std::string& cell) { return cell.empty(); });
            if (isEmpty)
                continue;

            const bool hasLineEnd = i + 1 < cells->size() || contents.ends_with('\n');
            if (hasLineEnd)
                cellsOfRow.resize(std::max(cellsOfRow.size(), names.size()));

            if (cellsOfRow.size() < names.size()) {
                LOG_ERR("[Texts] Row %zu of the spreadsheet, which begins with \"%s\", has fewer cells than the first one, so it is left out. The file may be cut off\n", i + 1, cellsOfRow.front().c_str());
                sheet.LeftOut++;
                continue;
            }

            const TranslatedRow row { cellsOfRow[id], cellsOfRow[form], "", cellsOfRow[main], cellsOfRow[words] };
            sheet.IDs.insert(row.ID);
            if (row.Words.empty())
                continue;

            const auto [first, isNew] = wordsByRow.insert({ { row.ID, row.Form }, row.Words });
            if (isNew) {
                sheet.Rows.push_back(row);
            } else if (first->second != row.Words) {
                LOG_ERR("[Texts] %s is in the spreadsheet twice, with \"%s\" and \"%s\". The first one is used\n", Describe(row).c_str(), first->second.c_str(), row.Words.c_str());
                sheet.LeftOut++;
            }
        }

        return sheet;
    }

    static std::string FindFreeCodeName(const std::vector<AssetEntry>& assets) {
        const auto isTaken = [&](const std::string& name) {
            return std::any_of(assets.begin(), assets.end(), [&](const AssetEntry& asset) { return asset.Header.Type == TextTable::TypeName && asset.Header.CodeName == name; });
        };

        std::string name = s_NewTableName;
        for (int number = 1; isTaken(name); number++)
            name = s_NewTableName + std::to_string(number);

        return name;
    }

    // Texts that stand in no table are kept in one file, for all languages. Its folder can be Texts, on a disk where that is the same
    static TableToTranslate* FindOrAddNewTable(const TranslatedProject& project, std::vector<TableToTranslate>& tables) {
        const std::string path = std::string(s_TextFolder) + s_NewTableName + AssetExtensions::Thebble;
        const auto found = std::find_if(tables.begin(), tables.end(), [&](const TableToTranslate& table) { return ToLowercase(table.Path) == ToLowercase(path); });
        if (found != tables.end())
            return &*found;

        std::error_code error;
        if (std::filesystem::exists(project.Folder / std::filesystem::u8path(path), error)) {
            LOG_ERR("[Texts] %s is there, but it isn't a text table that can be read\n", path.c_str());
            return nullptr;
        }

        const Ref<TextTable> table = CreateRef<TextTable>();
        table->SetCodeName(FindFreeCodeName(project.Assets));

        return &tables.emplace_back(TableToTranslate { path, table });
    }

    static void PutWords(TableToTranslate& table, const TranslatedRow& row, const std::string& code) {
        PluralForm form = PluralForm::Other;
        FindByName(GetEnumNames<PluralForm>(), row.Form, form);

        auto text = std::find_if(table.Texts.begin(), table.Texts.end(), [&](const TranslatedText& known) { return known.ID == row.ID; });
        if (text == table.Texts.end())
            text = table.Texts.insert(text, TranslatedText { row.ID });

        Translation* translation = FindTranslation(*text, code);
        if (!translation)
            translation = &text->Translations.emplace_back(Translation { code });

        std::string& place = form == PluralForm::Other ? translation->Words : translation->WordsByForm[form];
        if (!place.empty() && place != row.Words)
            LOG_WRN("[Texts] %s was \"%s\" and is \"%s\" now\n", Describe(row).c_str(), place.c_str(), row.Words.c_str());

        table.HasChanged |= place != row.Words;
        place = row.Words;
    }

    // Not a # inside of quotes, which only begin where a value does
    static bool HasComments(const std::filesystem::path& file) {
        std::string contents;
        std::error_code error;
        if (!std::filesystem::exists(file, error) || !LoadFile(file, contents))
            return false;

        char before = '\n', lastSign = '\n';
        for (size_t i = 0; i < contents.size(); i++) {
            const char letter = contents[i];
            const bool isSpace = letter == ' ' || letter == '\t';
            const bool isQuote = (letter == '"' || letter == '\'') && std::string(s_BeforeValue).find(lastSign) != std::string::npos;
            if (letter == '#' && (before == '\n' || before == ' ' || before == '\t'))
                return true;
            if (isQuote)
                i = std::min(FindEndOfQuoted(contents, i), contents.size()) - 1;

            before = letter;
            lastSign = isSpace ? lastSign : letter;
        }

        return false;
    }

    static void WarnAboutComments(const std::filesystem::path& folder, const std::vector<TableToTranslate>& tables) {
        std::string paths;
        for (const TableToTranslate& table : tables) {
            if (table.HasChanged && HasComments(folder / std::filesystem::u8path(table.Path)))
                paths += (paths.empty() ? "" : ", ") + table.Path;
        }

        if (!paths.empty())
            LOG_WRN("[Texts] These tables are saved now, and their comments are lost: %s. A Note stays, so write them as one\n", paths.c_str());
    }

    static bool SaveTables(const std::filesystem::path& folder, std::vector<TableToTranslate>& tables) {
        bool isSaved = true;
        for (TableToTranslate& table : tables) {
            if (!table.HasChanged)
                continue;

            table.Table->SetTexts(table.Texts);
            isSaved &= AssetFile::Save(*table.Table, folder / std::filesystem::u8path(table.Path));
        }

        return isSaved;
    }

    static KnownRows FindKnownRows(LoadedTexts& loaded, const std::string& mainCode, const std::string& code) {
        KnownRows known;
        for (TextToTranslate& text : FindTextsToTranslate(loaded)) {
            for (const TranslatedRow& row : MakeRows(text, mainCode, code))
                known.insert({ { row.ID, row.Form }, { row, text.Table, FindTranslation(text.Text, code) != nullptr } });
        }

        return known;
    }

    // Tells why, if the row has to be left out. Which words are newer is only known if the main ones have changed since
    static bool CanBePutIn(const TranslatedRow& row, const KnownRows& knownRows) {
        const auto known = knownRows.find({ row.ID, row.Form });
        if (known == knownRows.end()) {
            const auto sameID = knownRows.lower_bound({ row.ID, "" });
            if (sameID != knownRows.end() && sameID->first.first == row.ID)
                LOG_ERR("[Texts] %s has other forms than in the spreadsheet by now, so this row is left out. Write a new one\n", Describe(row).c_str());
            else
                LOG_ERR("[Texts] The project has no text %s any more, so this row is left out\n", Describe(row).c_str());

            return false;
        }

        const TranslatedRow& now = known->second.Row;
        if (IsErrorOfExcel(row.Words, now.MainWords)) {
            LOG_ERR("[Texts] %s has %s in the spreadsheet, so this row is left out. Excel took the words for a formula. Import all columns as text\n", Describe(row).c_str(), row.Words.c_str());
            return false;
        }

        if (now.MainWords == row.MainWords)
            return true;

        if (!now.Words.empty() && now.Words != row.Words) {
            LOG_ERR("[Texts] %s is \"%s\" now, and was \"%s\" when the spreadsheet was written. It keeps \"%s\", so \"%s\" is left out. If the new words are better, write them into %s yourself\n",
                Describe(row).c_str(), now.MainWords.c_str(), row.MainWords.c_str(), now.Words.c_str(), row.Words.c_str(), known->second.Table->Path.c_str());
            return false;
        }

        LOG_WRN("[Texts] %s has changed since it was translated. It was \"%s\" and is \"%s\"\n", Describe(row).c_str(), row.MainWords.c_str(), now.MainWords.c_str());

        return true;
    }

    // A text with forms can't be loaded without the words for all other numbers. One that is translated already has them, also if they are empty
    static std::set<std::string> FindThoseWithoutOther(const std::vector<TranslatedRow>& rows, const KnownRows& knownRows) {
        std::set<std::string> without, withOther;
        for (const TranslatedRow& row : rows) {
            const bool isOther = row.Form.empty() || row.Form == GetEnumNames<PluralForm>().at(PluralForm::Other);
            (isOther || knownRows.at({ row.ID, row.Form }).IsTranslated ? withOther : without).insert(row.ID);
        }

        for (const std::string& id : withOther)
            without.erase(id);

        return without;
    }

    static void WarnAboutMissing(const KnownRows& knownRows, const std::set<std::string>& ids) {
        std::set<std::string> missing;
        for (const auto& [idAndForm, known] : knownRows) {
            if (!ids.contains(idAndForm.first))
                missing.insert(idAndForm.first);
        }

        if (!missing.empty())
            LOG_WRN("[Texts] Texts of the project that aren't in the spreadsheet: %zu. They are new, or the file was cut off\n", missing.size());
    }

    bool ReadTranslation(const TranslatedProject& project, const std::string& typedCode, const std::filesystem::path& file) {
        const std::optional<std::string> code = FindCode(project.Languages, typedCode);
        const std::optional<SheetToRead> sheet = code ? ReadRows(file, project.Languages.front().Code, *code) : std::nullopt;
        if (!sheet)
            return false;

        std::optional<LoadedTexts> loaded = LoadTexts(project);
        if (!loaded)
            return false;

        std::vector<TableToTranslate>& tables = loaded->Tables;
        tables.reserve(tables.size() + 1);

        const KnownRows knownRows = FindKnownRows(*loaded, project.Languages.front().Code, *code);
        WarnAboutMissing(knownRows, sheet->IDs);

        std::vector<TranslatedRow> rows;
        std::copy_if(sheet->Rows.begin(), sheet->Rows.end(), std::back_inserter(rows), [&](const TranslatedRow& row) { return CanBePutIn(row, knownRows); });

        const std::set<std::string> withoutOther = FindThoseWithoutOther(rows, knownRows);
        for (const std::string& id : withoutOther)
            LOG_ERR("[Texts] %s is left out. It needs words in %s for the Form Other too\n", id.c_str(), code->c_str());

        for (const TranslatedRow& row : rows) {
            if (withoutOther.contains(row.ID))
                continue;

            TableToTranslate* itsTable = knownRows.at({ row.ID, row.Form }).Table;
            TableToTranslate* table = itsTable ? itsTable : FindOrAddNewTable(project, tables);
            if (!table)
                return false;

            PutWords(*table, row, *code);
        }

        WarnAboutComments(project.Folder, tables);
        const bool isSaved = SaveTables(project.Folder, tables);
        printf("Rows with words in %s: %zu\n", code->c_str(), sheet->Rows.size());

        return isSaved && sheet->LeftOut == 0 && rows.size() == sheet->Rows.size() && withoutOther.empty();
    }
}
