#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Commands.h>
#include <Core/ProjectSettings.h>
#include <Spreadsheet.h>
#include <Text/TextTable.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    constexpr char s_German[] = "German.csv";
    constexpr char s_Translated[] = "assets/texts/Translated.thebble";

    struct Camp {
        explicit Camp(const std::vector<Language>& languages = { { "en", "English" }, { "de", "Deutsch" }, { "pl", "Polski" } }) {
            AssetTypes::RegisterEngineTypes();

            ProjectSettings settings;
            settings.Name = "Camp";
            settings.RawFolder = "raw";
            settings.Languages = languages;
            REQUIRE(settings.Save(Folder / "Camp.thane"));
            fs::create_directories(Folder / "raw");
            fs::current_path(Folder.Path());
        }

        ~Camp() {
            fs::current_path(m_Before);
            AssetManager::Open(Folder / "missing", "raw");
        }

        static std::string MakeStart(const std::string& name, const std::string& type, char idEnd) {
            return "Thebble: 1\nType: " + type + "\nId: 11111111-1111-4111-8111-11111111111" + idEnd + "\nCodeName: " + name + "\nTypeVersion: 1\nData:\n";
        }

        void AddTexts(const std::string& texts) const { Save("assets/Texts.thebble", MakeStart("Texts", "TextTable", '1') + "  Texts:\n" + texts); }
        void AddGate(const std::string& parts) const { Save("assets/Gate.thebble", MakeStart("Gate", "Dialogue", '2') + "  Parts:\n" + parts); }

        void Save(const std::string& name, const std::string& contents) const { REQUIRE(SaveFile(Folder / name, contents)); }

        std::string Read(const std::string& name) const {
            std::string contents;
            REQUIRE(LoadFile(Folder / name, contents));
            return contents;
        }

        SpreadsheetRows ReadRows() const { return ReadSpreadsheet(Read(s_German)).value(); }

        std::vector<TranslatedText> LoadTexts(const std::string& name) const {
            const Ref<TextTable> table = AssetFile::Load<TextTable>(Folder / name);
            REQUIRE(table);
            return table->GetTexts();
        }

        // Puts words into the last column
        void Translate(const std::vector<std::string>& words) const {
            SpreadsheetRows rows = ReadRows();
            REQUIRE(rows.size() == words.size() + 1);
            for (size_t i = 0; i < words.size(); i++)
                rows[i + 1].back() = words[i];

            Save(s_German, WriteSpreadsheet(rows));
        }

        TempFolder Folder;

    private:
        fs::path m_Before = fs::current_path();
    };
}

TEST_SUITE("Translation") {
    TEST_CASE("There and back: words come into their table, and those without one into a new one") {
        const Camp camp;
        camp.AddTexts("    Hi: { Note: \"Short, please\", en: \"Hi, \\\"you\\\"\", de: Hallo }\n    Bye: { en: \"Good\\nbye\" }\n");
        camp.AddGate("    Start:\n      - Say: { ID: Gate.Start.1, Text: Halt! }\n      - Say: { ID: Gate.Start.1, Text: Halt! }\n      - Say: Without an ID\n");
        const WarningLog warnings;
        REQUIRE(Commands::WriteTexts("DE", s_German));
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("without an ID, which aren't in it: 1. thane texts name") != std::string::npos);
        CHECK(camp.ReadRows() == SpreadsheetRows {
            { "ID", "Form", "Note", "en", "de" },
            { "Hi", "", "Short, please", "Hi, \"you\"", "Hallo" },
            { "Bye", "", "", "Good\nbye", "" },
            { "Gate.Start.1", "", "", "Halt!", "" } });

        camp.Translate({ "Hallo", "Auf\nWiedersehen", "Halt; \"Stopp\"!" });
        const ErrorLog errors;
        REQUIRE(Commands::ReadTexts("de", s_German));
        CHECK(warnings.Warnings.size() == 1);
        CHECK(errors.Errors.empty());

        const std::vector<TranslatedText> texts = camp.LoadTexts("assets/Texts.thebble");
        REQUIRE(texts.size() == 2);
        CHECK(texts[0].Note == "Short, please");
        CHECK(texts[1].Translations == std::vector<Translation> { { "en", "Good\nbye" }, { "de", "Auf\nWiedersehen" } });

        const std::vector<TranslatedText> others = camp.LoadTexts(s_Translated);
        REQUIRE(others.size() == 1);
        CHECK(others[0].ID == "Gate.Start.1");
        CHECK(others[0].Translations == std::vector<Translation> { { "de", "Halt; \"Stopp\"!" } });

        fs::remove(s_German);
        REQUIRE(Commands::WriteTexts("de", s_German));
        CHECK(camp.ReadRows().back().back() == "Halt; \"Stopp\"!");
        REQUIRE(Commands::ReadTexts("de", s_German));
        CHECK(camp.LoadTexts(s_Translated).size() == 1);
    }

    TEST_CASE("Who says a line stands in its note, unless it has one, and is never put into a table") {
        const Camp camp;
        camp.AddTexts("    Hi: { Note: Loud, en: Hi }\n    Bye: { en: Bye }\n");
        camp.AddGate("    Start:\n      - { By: Guard, Say: { ID: Hi } }\n      - { By: Guard, Say: { ID: Bye } }\n      - { By: Smith, Say: { ID: Gate.Start.1, Text: Ho } }\n"
                     "      - { By: Guard, Say: { ID: Gate.Start.1, Text: Ho } }\n      - { Answers: [{ Say: { ID: Gate.Start.2, Text: \"Yes\" } }] }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));
        CHECK(camp.ReadRows() == SpreadsheetRows {
            { "ID", "Form", "Note", "en", "de" },
            { "Hi", "", "Loud", "Hi", "" },
            { "Bye", "", "Guard", "Bye", "" },
            { "Gate.Start.1", "", "Smith", "Ho", "" },
            { "Gate.Start.2", "", "", "Yes", "" } });

        camp.Translate({ "Hallo", "Ciao", "He", "Ja" });
        REQUIRE(Commands::ReadTexts("de", s_German));
        CHECK(camp.LoadTexts("assets/Texts.thebble")[1].Note.empty());
        CHECK(camp.LoadTexts(s_Translated)[0].Note.empty());
    }

    TEST_CASE("A text with forms has a row for each form of that language") {
        const Camp camp;
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: \"{Laps} laps\" } }\n");
        REQUIRE(Commands::WriteTexts("pl", s_German));
        const SpreadsheetRows rows = camp.ReadRows();
        REQUIRE(rows.size() == 5);
        CHECK(rows[1] == std::vector<std::string> { "Laps", "One", "", "A lap", "" });
        CHECK(rows[2] == std::vector<std::string> { "Laps", "Few", "", "{Laps} laps", "" });

        camp.Translate({ "a", "b", "c", "" });
        const ErrorLog log;
        CHECK_FALSE(Commands::ReadTexts("pl", s_German));
        CHECK(log.Errors.size() == 1);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations.size() == 1);

        camp.Translate({ "a", "b", "c", "d" });
        REQUIRE(Commands::ReadTexts("pl", s_German));
        const Translation polish = camp.LoadTexts("assets/Texts.thebble")[0].Translations[1];
        CHECK(polish.Words == "d");
        CHECK(polish.WordsByForm == std::map<PluralForm, std::string> { { PluralForm::One, "a" }, { PluralForm::Few, "b" }, { PluralForm::Many, "c" } });
    }

    TEST_CASE("A file that is there already stays as it is, and one that can't be read ends it") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi }\n");
        camp.Save(s_German, "Translated");
        CHECK_FALSE(Commands::WriteTexts("de", s_German));
        CHECK(camp.Read(s_German) == "Translated");

        for (const char* broken : { "    Hi: { en: \"Hi }\n", "    Hi: { en: Hi }\n    Bye: Ciao\n" }) {
            camp.AddTexts(broken);
            CHECK_FALSE(Commands::WriteTexts("de", "New.csv"));
        }
        camp.AddTexts("    Hi: { en: Hi }\n");
        camp.AddGate("    Start:\n      - { Say: Hi\n");
        CHECK_FALSE(Commands::WriteTexts("de", "New.csv"));
        CHECK_FALSE(fs::exists("New.csv"));
    }

    TEST_CASE("Words that were changed since they were translated are listed, and a text that is gone is a problem") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi }\n    Bye: { en: Bye }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));
        camp.Translate({ "Hallo", "Ciao" });

        camp.AddTexts("    Hi: { en: Hey }\n    Bye: { en: Bye }\n");
        const WarningLog warnings;
        CHECK(Commands::ReadTexts("de", s_German));
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Hi has changed since it was translated. It was \"Hi\" and is \"Hey\"") != std::string::npos);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "Hallo");

        camp.AddTexts("    Hi: { en: Hi }\n");
        const ErrorLog errors;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("no text Bye") != std::string::npos);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations.size() == 2);
    }

    TEST_CASE("An empty cell changes nothing, and a table without anything new isn't written") {
        const Camp camp;
        camp.AddTexts("    # Greetings\n    Hi: { en: Hi, de: Hallo }\n    Bye: { en: Bye }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));
        const std::string before = camp.Read("assets/Texts.thebble");
        REQUIRE(Commands::ReadTexts("de", s_German));
        CHECK(camp.Read("assets/Texts.thebble") == before);
        CHECK_FALSE(fs::exists(camp.Folder / "assets/texts"));

        camp.Translate({ "", "Ciao" });
        std::string whenWarned;
        const uint32_t sink = Log::AddSink([&](LogLevel level, const char* message) {
            if (std::string(message).find("their comments are lost: Texts.thebble") != std::string::npos)
                whenWarned = camp.Read("assets/Texts.thebble");
        }, false);
        REQUIRE(Commands::ReadTexts("de", s_German));
        Log::RemoveSink(sink);
        CHECK(whenWarned == before);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "Hallo");
    }

    TEST_CASE("Columns are found by their names wherever they stand, also beside a language called id") {
        const Camp camp({ { "en", "English" }, { "id", "Bahasa Indonesia" } });
        camp.AddTexts("    Hi: { en: Hi }\n");
        REQUIRE(Commands::WriteTexts("id", s_German));
        CHECK(camp.ReadRows()[0] == std::vector<std::string> { "ID", "Form", "Note", "en", "id" });

        camp.Save(s_German, "id,EN,Form,ID,Note\nHalo,Hi,,Hi,\n");
        REQUIRE(Commands::ReadTexts("id", s_German));
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "Halo");

        const Camp indonesian({ { "id", "Bahasa Indonesia" }, { "en", "English" } });
        indonesian.AddTexts("    Hi: { id: Halo }\n");
        indonesian.Save(s_German, "ID,Form,id,en\nHi,,Halo,Hi\n");
        const WarningLog warnings;
        REQUIRE(Commands::ReadTexts("en", s_German));
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A second reading puts new lines into the same new file, also if its folder is Texts") {
        const Camp camp;
        camp.AddGate("    Start:\n      - Say: { ID: A, Text: One }\n");
        fs::create_directories(camp.Folder / "assets/Texts");
        camp.Save(s_German, "ID,Form,en,de\nA,,One,Eins\n");
        REQUIRE(Commands::ReadTexts("de", s_German));

        const bool ignoresCase = fs::exists(camp.Folder / "assets/TEXTS");
        const std::string file = ignoresCase ? "assets/Texts/Translated.thebble" : s_Translated;
        camp.AddGate("    Start:\n      - Say: { ID: A, Text: One }\n      - Say: { ID: B, Text: Two }\n");
        camp.Save(s_German, "ID,Form,en,de\nA,,One,Eins\nB,,Two,Zwei\n");
        REQUIRE(Commands::ReadTexts("de", s_German));
        const std::vector<TranslatedText> texts = camp.LoadTexts(file);
        REQUIRE(texts.size() == 2);
        CHECK(texts[1].Translations[0].Words == "Zwei");
    }

    TEST_CASE("What Excel made an error of is left out, and the other rows are read") {
        for (const char* error : { "#NAME?", "#WERT!", "#N/A" }) {
            CAPTURE(error);
            const Camp camp;
            camp.AddTexts("    Hi: { en: Hi, de: Hallo }\n    Bye: { en: Bye }\n    Tag: { en: \"#WOW!\" }\n");
            camp.Save(s_German, "ID,Form,en,de\nHi,,Hi," + std::string(error) + "\nBye,,Bye,Ciao\nTag,,#WOW!,#TOLL!\n");
            const ErrorLog log;
            CHECK_FALSE(Commands::ReadTexts("de", s_German));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Hi has " + std::string(error) + " in the spreadsheet") != std::string::npos);

            const std::vector<TranslatedText> texts = camp.LoadTexts("assets/Texts.thebble");
            CHECK(texts[0].Translations[1].Words == "Hallo");
            CHECK(texts[1].Translations[1].Words == "Ciao");
            CHECK(texts[2].Translations[1].Words == "#TOLL!");
        }
    }

    TEST_CASE("Only what the spreadsheet has is changed, and a text whose forms are others now says so") {
        const Camp camp;
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: Laps }, de: { One: Runde, Other: \"\" } }\n    Hi: { en: Hi }\n");
        camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,Hallo\n");
        REQUIRE(Commands::ReadTexts("de", s_German));
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations.size() == 2);

        camp.Save(s_German, "ID,Form,en,de\nLaps,,Laps,Runden\n");
        const ErrorLog log;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Laps has other forms than in the spreadsheet") != std::string::npos);
    }

    TEST_CASE("A comment behind words is lost with a warning too, and a sign in quotes isn't one") {
        for (const bool hasComment : { true, false }) {
            CAPTURE(hasComment);
            const Camp camp;
            camp.AddTexts(hasComment ? "    Hi: { en: Hi }  # to a friend\n" : "    Hi: { en: \"Team # 1\", Note: 'It''s # 2' }\n    Bye: { en: C#4 }\n");
            camp.Save(s_German, "ID,Form,en,de\nHi,," + std::string(hasComment ? "Hi,Hallo\n" : "Team # 1,Hallo\nBye,,C#4,\n"));
            const WarningLog log;
            REQUIRE(Commands::ReadTexts("de", s_German));
            CHECK(log.Warnings.size() == (hasComment ? 1 : 0));
        }
    }

    TEST_CASE("A sheet that was filled in only elsewhere takes no words away, also with an empty Other") {
        const Camp camp;
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: Laps }, de: { One: Runde, Other: \"\" } }\n    Hi: { en: Hi }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));
        camp.Translate({ "Runde", "", "Hallo" });
        const ErrorLog log;
        CHECK(Commands::ReadTexts("de", s_German));
        CHECK(log.Errors.empty());

        const std::vector<TranslatedText> texts = camp.LoadTexts("assets/Texts.thebble");
        REQUIRE(texts[0].Translations.size() == 2);
        CHECK(texts[0].Translations[1].WordsByForm.at(PluralForm::One) == "Runde");
        CHECK(texts[1].Translations[1].Words == "Hallo");
    }

    TEST_CASE("An error of Excel is one too if the main words in the spreadsheet became the same") {
        const Camp camp;
        camp.AddTexts("    Speed: { en: +Speed, de: +Tempo }\n    New: { en: +New }\n");
        camp.Save(s_German, "ID,Form,en,de\nSpeed,,#NAME?,#NAME?\nNew,,#NAME?,#NAME?\n");
        const ErrorLog log;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        CHECK(log.Errors.size() == 2);

        const std::vector<TranslatedText> texts = camp.LoadTexts("assets/Texts.thebble");
        CHECK(texts[0].Translations[1].Words == "+Tempo");
        CHECK(texts[1].Translations.size() == 1);
    }

    TEST_CASE("Words of an old spreadsheet don't replace newer ones") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi, de: Hallo }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));

        camp.AddTexts("    Hi: { en: Hey, de: He }\n");
        const ErrorLog log;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Hi is \"Hey\" now, and was \"Hi\" when the spreadsheet was written. It keeps \"He\", so \"Hallo\" is left out. If the new words are better, write them into Texts.thebble yourself") != std::string::npos);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "He");
    }

    TEST_CASE("Of two rows for one text the first one is read, and other words in the second one are a problem") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi }\n");
        camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,Hallo\nHi,,Hi,Hallo\n");
        CHECK(Commands::ReadTexts("de", s_German));

        camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,Hallo\nHi,,Hi,Moin\n");
        const ErrorLog log;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Hi is in the spreadsheet twice, with \"Hallo\" and \"Moin\"") != std::string::npos);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "Hallo");
    }

    TEST_CASE("A spreadsheet that was cut off says so, and what it has is read") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi }\n    Bye: { en: Bye }\n    Yes: { en: \"Yes\" }\n");
        camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,Hallo\nBye,,By");
        const ErrorLog errors;
        const WarningLog warnings;
        CHECK_FALSE(Commands::ReadTexts("de", s_German));
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Row 3 of the spreadsheet, which begins with \"Bye\", has fewer cells") != std::string::npos);
        REQUIRE(warnings.Warnings.size() == 2);
        CHECK(warnings.Warnings[0].find("has no line end") != std::string::npos);
        CHECK(warnings.Warnings[1].find("aren't in the spreadsheet: 2") != std::string::npos);
        CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations[1].Words == "Hallo");
    }

    TEST_CASE("Empty cells that Excel leaves out at the end of a row are only empty") {
        const char* sheets[] = {
            "ID,Form,en,de\r\nHi,,Hi,Hallo\r\nBye,,Bye\r\nYes,,Yes,Ja\r\n",
            "ID,Form,en,de,\r\nHi,,Hi,Hallo\r\nBye,,Bye,,Which one?\r\nYes,,Yes,Ja\r\n"
        };
        for (const char* sheet : sheets) {
            CAPTURE(sheet);
            const Camp camp;
            camp.AddTexts("    Hi: { en: Hi }\n    Bye: { en: Bye }\n    \"Yes\": { en: \"Yes\" }\n");
            camp.Save(s_German, sheet);
            const ErrorLog errors;
            const WarningLog warnings;
            CHECK(Commands::ReadTexts("de", s_German));
            CHECK(errors.Errors.empty());
            CHECK(warnings.Warnings.empty());

            const std::vector<TranslatedText> texts = camp.LoadTexts("assets/Texts.thebble");
            REQUIRE(texts.size() == 3);
            CHECK(texts[0].Translations.back() == Translation { "de", "Hallo" });
            CHECK(texts[1].Translations.size() == 1);
            CHECK(texts[2].Translations.back() == Translation { "de", "Ja" });
        }
    }

    TEST_CASE("Other words that were there already are replaced with a warning that has the form in it") {
        const Camp camp;
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: Laps }, de: { One: Runde, Other: Runden } }\n");
        REQUIRE(Commands::WriteTexts("de", s_German));
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: Laps }, de: { One: Eine Runde, Other: Runden } }\n");

        const ErrorLog errors;
        const WarningLog warnings;
        CHECK(Commands::ReadTexts("de", s_German));
        CHECK(errors.Errors.empty());
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Laps (One) was \"Eine Runde\" and is \"Runde\" now") != std::string::npos);
    }

    TEST_CASE("What stands in no table gets into one file for all languages, with a name that is free") {
        const Camp camp;
        camp.Save("assets/Old.thebble", Camp::MakeStart("Translated", "TextTable", '3') + "  Texts:\n    Hi: { en: Hi, de: Hallo, pl: Hej }\n");
        camp.AddGate("    Start:\n      - Say: { ID: A, Text: One }\n");
        camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,\nA,,One,Eins\n");
        REQUIRE(Commands::ReadTexts("de", s_German));
        camp.Save(s_German, "ID,Form,en,pl\nHi,,Hi,\nA,,One,Jeden\n");
        REQUIRE(Commands::ReadTexts("pl", s_German));

        const std::vector<TranslatedText> texts = camp.LoadTexts(s_Translated);
        REQUIRE(texts.size() == 1);
        CHECK(texts[0].Translations == std::vector<Translation> { { "de", "Eins" }, { "pl", "Jeden" } });
        CHECK(AssetFile::ReadHeader(camp.Folder / s_Translated)->CodeName == "Translated1");
    }

    TEST_CASE("While a file with texts is left out of the assets, nothing is written or read") {
        const std::string table = Camp::MakeStart("Texts", "TextTable", '3') + "  Texts:\n    Bye: { en: Bye }\n";
        const std::pair<const char*, std::string> leftOut[] = {
            { "assets/More.thebble", "<<<<<<< HEAD\n" + table },
            { "assets/Texts copy.thebble", Camp::MakeStart("Copy", "TextTable", '1') + "  Texts:\n    Hi: { en: Hi }\n" },
            { "assets/Shop.thebble", "<<<<<<< HEAD\n" + Camp::MakeStart("Shop", "Dialogue", '4') + "  Parts:\n    Start:\n      - Say: { ID: A, Text: One }\n" }
        };
        for (const auto& [name, contents] : leftOut) {
            CAPTURE(name);
            const Camp camp;
            camp.AddTexts("    Hi: { en: Hi }\n");
            camp.Save(name, contents);
            CHECK_FALSE(Commands::WriteTexts("de", s_German));
            CHECK_FALSE(fs::exists(s_German));

            camp.Save(s_German, "ID,Form,en,de\nHi,,Hi,Hallo\n");
            const ErrorLog log;
            CHECK_FALSE(Commands::ReadTexts("de", s_German));
            CHECK(log.Errors.back().find("Without all of its texts nothing is written or read") != std::string::npos);
            CHECK(camp.LoadTexts("assets/Texts.thebble")[0].Translations.size() == 1);
        }
    }

    TEST_CASE("A language that isn't there, the main one and a file with other columns are refused") {
        const Camp camp;
        camp.AddTexts("    Hi: { en: Hi }\n");
        const auto findError = [&](const std::function<bool()>& run) {
            const ErrorLog log;
            CHECK_FALSE(run());
            REQUIRE(log.Errors.size() == 1);
            return log.Errors[0];
        };
        CHECK(findError([] { return Commands::WriteTexts("dee", s_German); }).find("dee isn't a language of the project. Did you mean de?") != std::string::npos);
        CHECK(findError([] { return Commands::WriteTexts("en", s_German); }).find("en is the main language") != std::string::npos);
        CHECK(findError([] { return Commands::ReadTexts("de", s_German); }).find("Couldn't open") != std::string::npos);

        camp.Save(s_German, "ID,en,pl\nHi,Hi,Cześć\n");
        CHECK(findError([] { return Commands::ReadTexts("de", s_German); }).find("needs the columns ID, Form, en and de") != std::string::npos);
    }
}
