#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( ID   );
    Str( Text );

    Str( Place );

    struct Project {
        TempFolder Folder;

        explicit Project(const std::string& menu, const std::string& race = "") {
            AssetTypes::RegisterEngineTypes();
            WriteTable("Menu", menu);
            WriteTable("Race", race);

            REQUIRE(Languages::Use({ { "en", "English" }, { "de", "Deutsch" }, { "pl", "Polski" } }, "en"));
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        ~Project() {
            AssetManager::Open(Folder / "missing", "raw");
            Languages::Use({}, "");
        }

        void WriteTable(const std::string& name, const std::string& texts) {
            const std::string header = "Thebble: 1\nType: TextTable\nId: " + Thane::GUID::Generate().ToString() + "\nTypeVersion: 1\nData:\n  Texts:\n";
            REQUIRE(SaveFile(Folder / ("assets/texts/" + name + ".thebble"), header + texts));
        }
    };

    Text MakeWithWordsBeside(const std::string& id, const std::string& words) {
        YAML::Node saved;
        saved[Str::ID] = id;
        saved[Str::Text] = words;

        Text text;
        text.Load(saved);
        return text;
    }

    void CheckOnly(const std::vector<std::string>& messages, const std::string& expected) {
        REQUIRE(messages.size() == 1);
        CAPTURE(messages[0]);
        CHECK(messages[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("TextTables") {
    TEST_CASE("Texts of all tables are in the language that is on, and change with it") {
        Project project("    Continue: { en: Continue, de: Weiter }\n    Empty: { en: \"\", de: \"\" }\n",
                        "    Finished: { en: \"You finished as number {Place}: {Item}\", de: \"Du bist Nummer {Place}: {Item}\" }\n");
        ErrorLog errors;
        WarningLog warnings;

        const Text finished = TextID("Finished", { { Str::Place, 2 }, { "Item", TextID("Continue") } });
        const Text before = finished;
        TextComponent component(TextID("Continue"));

        CHECK(finished.Get() == "You finished as number 2: Continue");
        CHECK(component.GetWords() == "Continue");

        Languages::Set("de");
        CHECK(finished.Get() == "Du bist Nummer 2: Weiter");
        CHECK(finished.GetRichText() == "Du bist Nummer 2: Weiter");
        CHECK(component.GetWords() == "Weiter");
        CHECK(TextID("Empty").Get().empty());
        CHECK(Text("Continue").Get() == "Continue");
        CHECK(finished == before);

        CHECK(errors.Errors.empty());
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("An ID that isn't there is shown, with one error and the closest one") {
        Project project("    Continue: { en: Continue }\n", "    Finished: { en: Done }\n");
        ErrorLog log;
        for (int i = 0; i < 2; i++)
            CHECK(TextID("Contineu[b]").GetRichText() == "Contineu[[b]");
        Languages::Set("de");
        CHECK(TextID("Contineu[b]").Get() == "Contineu[b]");
        CheckOnly(log.Errors, "No text table has the ID Contineu[b]. Did you mean Continue?");
    }

    TEST_CASE("Without words in this language, those of the main language are shown, with one warning") {
        Project project("    Continue: { en: Continue }\n");
        ErrorLog errors;
        WarningLog warnings;
        CHECK(TextID("Continue").Get() == "Continue");
        CHECK(warnings.Warnings.empty());

        Languages::Set("de");
        for (int i = 0; i < 2; i++)
            CHECK(TextID("Continue").Get() == "Continue");
        CheckOnly(warnings.Warnings, "Continue has no words in de. Those in en are shown");
        warnings.Warnings.clear();

        Languages::Set("pl");
        CHECK(TextID("Continue").Get() == "Continue");
        CheckOnly(warnings.Warnings, "Continue has no words in pl. Those in en are shown");
        warnings.Warnings.clear();

        Languages::Set("de");
        CHECK(TextID("Continue").Get() == "Continue");
        CHECK(warnings.Warnings.empty());
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Without words in the main language either, the ID is shown, with one error") {
        Project project("    Continue: { Note: For the menu }\n    Back: { de: Zurück }\n");
        Languages::Set("de");
        ErrorLog log;
        CHECK(TextID("Back").Get() == "Zurück");
        CHECK(log.Errors.empty());

        for (int i = 0; i < 2; i++)
            CHECK(TextID("Continue").Get() == "Continue");
        CheckOnly(log.Errors, "Continue in texts/Menu.thebble has no words in en, the main language");
    }

    TEST_CASE("The same ID in two tables is an error that names both, and the first one by path is used") {
        Project project("    Go: { en: First }\n", "    Go: { en: Second }\n    Stop: { en: Stop }\n");
        ErrorLog log;
        CHECK(TextID("Go").Get() == "First");
        CHECK(TextID("Stop").Get() == "Stop");
        CheckOnly(log.Errors, "Go is in texts/Menu.thebble and again in texts/Race.thebble");
    }

    TEST_CASE("Words beside an ID are those of the main language, and only the others come from a table") {
        Project project("    Go: { de: Los }\n    Both: { en: In the table, de: Beide }\n");
        ErrorLog errors;
        WarningLog warnings;
        CHECK(MakeWithWordsBeside("Go", "Go on").Get() == "Go on");
        CHECK(MakeWithWordsBeside("Unknown", "Nowhere").Get() == "Nowhere");
        CHECK(warnings.Warnings.empty());

        for (int i = 0; i < 2; i++)
            CHECK(MakeWithWordsBeside("Both", "Beside").Get() == "Beside");
        CheckOnly(warnings.Warnings, "Both has words in en beside its ID and also in texts/Menu.thebble");
        warnings.Warnings.clear();

        Languages::Set("de");
        CHECK(MakeWithWordsBeside("Go", "Go on").Get() == "Los");
        CHECK(MakeWithWordsBeside("Both", "Beside").Get() == "Beide");
        CHECK(warnings.Warnings.empty());

        CHECK(MakeWithWordsBeside("Unknown", "Nowhere").Get() == "Nowhere");
        CheckOnly(warnings.Warnings, "Unknown has no words in de");
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("A text that lost its words to a mistake is still known") {
        Project project("    Go: { en: }\n");
        ErrorLog log;
        CHECK(TextID("Go").Get() == "Go");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("en of Go has no words") != std::string::npos);
        CHECK(log.Errors[1].find("Go in texts/Menu.thebble has no words in en, the main language") != std::string::npos);
    }

    TEST_CASE("Words beside an ID win over those of the main language in a table, also when another language is on") {
        Project project("    OnlyMain: { en: In the table }\n");
        WarningLog log;
        Languages::Set("de");
        for (int i = 0; i < 2; i++)
            CHECK(MakeWithWordsBeside("OnlyMain", "Beside").Get() == "Beside");

        REQUIRE(log.Warnings.size() == 2);
        CHECK(log.Warnings[0].find("OnlyMain has words in en beside its ID and also in texts/Menu.thebble") != std::string::npos);
        CHECK(log.Warnings[1].find("OnlyMain has no words in de. Those in en are shown") != std::string::npos);
    }

    TEST_CASE("A misspelled value in one language is an error that names the ID") {
        Project project("    Finished: { en: \"Number {Place}\", de: \"Nummer {Plaec}\" }\n");
        ErrorLog log;
        const Text finished = TextID("Finished", { { Str::Place, 2 } });
        CHECK(finished.Get() == "Number 2");
        CHECK(log.Errors.empty());

        Languages::Set("de");
        CHECK(finished.Get() == "Nummer {Plaec}");
        CheckOnly(log.Errors, "{Plaec} in \"Nummer {Plaec}\" of the ID Finished is no value, action or input. Did you mean {Place}?");
    }

    TEST_CASE("Another project has its own texts") {
        Project first("    Go: { en: First }\n");
        CHECK(TextID("Go").Get() == "First");

        TempFolder empty;
        REQUIRE(AssetManager::Open(empty.Path(), "raw"));
        ErrorLog log;
        CHECK(TextID("Go").Get() == "Go");
        CheckOnly(log.Errors, "No text table has the ID Go");

        first.WriteTable("Menu", "    Go: { en: Second }\n");
        REQUIRE(AssetManager::Open(first.Folder.Path(), "raw"));
        CHECK(TextID("Go").Get() == "Second");
    }

    TEST_CASE("Other languages for the same project read the tables again") {
        Project project("    Go: { en: Go, de: Los, pl: Start, fr: Allez }\n");
        REQUIRE(Languages::Use({ { "en", "English" } }, "en"));
        CHECK(TextID("Go").Get() == "Go");

        REQUIRE(Languages::Use({ { "pl", "Polski" }, { "en", "English" }, { "fr", "Français" }, { "de", "Deutsch" } }, "en"));
        ErrorLog errors;
        WarningLog warnings;
        CHECK(TextID("Go").Get() == "Go");
        Languages::Set("de");
        CHECK(TextID("Go").Get() == "Los");
        Languages::Set("pl");
        CHECK(TextID("Go").Get() == "Start");
        CHECK(errors.Errors.empty());
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("The number decides which form is shown, by the rule of each language") {
        Project project(R"(    LapsLeft:
      en: { One: "{Laps} lap left", Other: "{Laps} laps left" }
      pl: { One: "{Laps} okrążenie", Few: "{Laps} okrążenia", Many: "{Laps} okrążeń", Other: "{Laps} okrążenia" }
      ar: { Zero: "لا لفات", One: "لفة واحدة", Two: "لفتان", Few: "{Laps} لفات", Many: "{Laps} لفة", Other: "{Laps} من اللفات" }
      tlh: { One: "wa' {Laps}", Other: "Hoch {Laps}" }
)");
        REQUIRE(Languages::Use({ { "en", "English" }, { "pl", "Polski", ",", " " }, { "ar", "العربية" }, { "tlh", "tlhIngan Hol" } }, "en"));
        ErrorLog errors;
        WarningLog warnings;

        const std::pair<const char*, std::vector<std::pair<TextValue, const char*>>> languages[] = {
            { "en", { { 0, "0 laps left" }, { 1, "1 lap left" }, { 1.0f, "1 lap left" }, { 1.5, "1.5 laps left" }, { 21, "21 laps left" } } },
            { "pl", { { 1, "1 okrążenie" }, { 3, "3 okrążenia" }, { 5, "5 okrążeń" }, { 1.5, "1,5 okrążenia" }, { 12000, "12 000 okrążeń" } } },
            { "ar", { { 0, "لا لفات" }, { 1, "لفة واحدة" }, { 2, "لفتان" }, { 5, "5 لفات" }, { 11, "11 لفة" }, { 100, "100 من اللفات" } } },
            { "tlh", { { 1, "wa' 1" }, { 2, "Hoch 2" }, { 0, "Hoch 0" } } }
        };
        for (const auto& [code, numbers] : languages) {
            Languages::Set(code);
            for (const auto& [number, shown] : numbers) {
                CHECK(TextID("LapsLeft", { { "Laps", number } }).Get() == shown);
                CHECK(TextID("LapsLeft", { { "Laps", number } }).GetRichText() == shown);
            }
        }
        CHECK(errors.Errors.empty());
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("Count names the value that decides, and it counts with the digits that are shown") {
        Project project(R"(    Found:
      Count: Coins
      en: { One: "{Player} found the last coin", Other: "{Player} found {Coins} coins" }
    Wait: { en: { One: "{Seconds} second", Other: "{Seconds:1} seconds" }, de: { Other: "{Seconds:0} Sekunden", One: "{Seconds:0} Sekunde" } }
)");
        ErrorLog log;
        CHECK(TextID("Found", { { "Player", "Ann" }, { "Coins", 1 } }).Get() == "Ann found the last coin");
        CHECK(TextID("Found", { { "Player", 1 }, { "Coins", 3 } }).Get() == "1 found 3 coins");

        const Text wait = TextID("Wait", { { "Seconds", 1.2 } });
        CHECK(TextID("Wait", { { "Seconds", 1 } }).Get() == "1.0 seconds");
        CHECK(wait.Get() == "1.2 seconds");
        Languages::Set("de");
        CHECK(wait.Get() == "1 Sekunde");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Forms without a number to decide are one error, and those of Other are shown") {
        Project project(R"(    NoCount: { en: { One: "{A} {B} lap", Other: "{A} {B} laps" } }
    WrongCount: { Count: Lasp, en: { One: "{Laps} lap", Other: "{Laps} laps" } }
    WordCount: { en: { One: "{Laps} lap", Other: "{Laps} laps" } }
)");
        const std::pair<Text, std::pair<const char*, const char*>> broken[] = {
            { TextID("NoCount", { { "A", 1 }, { "B", 1 } }), { "1 1 laps", "NoCount have forms for a number, but Count has to name the value that decides, because there isn't exactly one" } },
            { TextID("WrongCount", { { "Laps", 1 } }), { "1 laps", "WrongCount have forms for a number, but Lasp isn't among the values of the text" } },
            { TextID("WordCount", { { "Laps", "one" } }), { "one laps", "WordCount have forms for a number, but Laps isn't one. Those of Other are shown" } }
        };
        for (const auto& [text, expected] : broken) {
            ErrorLog log;
            for (int i = 0; i < 2; i++)
                CHECK(text.Get() == expected.first);
            CheckOnly(log.Errors, expected.second);
        }
    }

    TEST_CASE("Without words in this language, the main one's own rule counts, and a form that no number takes is a warning") {
        Project project("    Laps: { en: { Zero: No laps, One: \"{Laps} lap\", Other: \"{Laps} laps\" } }\n");
        WarningLog log;
        Languages::Set("pl");
        CHECK(TextID("Laps", { { "Laps", 1 } }).Get() == "1 lap");
        CHECK(TextID("Laps", { { "Laps", 3 } }).Get() == "3 laps");
        CHECK(TextID("Laps", { { "Laps", 0 } }).Get() == "0 laps");
        REQUIRE(log.Warnings.size() == 2);
        CHECK(log.Warnings[0].find("Laps in texts/Menu.thebble has Zero in en, but no number takes that form there") != std::string::npos);
        CHECK(log.Warnings[1].find("Laps has no words in pl") != std::string::npos);
    }

    TEST_CASE("Capitals don't matter in the code of a language") {
        Project project("    Go: { EN: Go, De: Los }\n");
        WarningLog log;
        Languages::Set("de");
        CHECK(TextID("Go").Get() == "Los");
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("A language that the project doesn't have is one warning for each table") {
        Project project("    Go: { en: Go, dee: Los }\n    Stop: { en: Stop, dee: Halt }\n");
        WarningLog log;
        CHECK(TextID("Go").Get() == "Go");
        CheckOnly(log.Warnings, "texts/Menu.thebble has words in dee, which isn't a language of the project. Did you mean de?");
    }
}
