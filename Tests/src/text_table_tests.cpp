#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    using Words = std::vector<Translation>;

    const std::string s_Header = "Thebble: 1\nType: TextTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n";

    Ref<TextTable> LoadTable(const TempFolder& folder, const std::string& data) {
        AssetTypes::RegisterEngineTypes();
        REQUIRE(SaveFile(folder / "Menu.thebble", s_Header + data));
        return AssetFile::Load<TextTable>(folder / "Menu.thebble");
    }
}

TEST_SUITE("TextTable") {
    TEST_CASE("It has a note and the words in each language, in the order of the file") {
        TempFolder folder;
        ErrorLog log;
        const Ref<TextTable> table = LoadTable(folder, R"(  Texts:
    Finished:
      Note: Shown after a race.
      en: "You finished as number {Place}."
      de: "Du bist Nummer {Place}."
    Continue: { en: Continue, no: "" }
    Year: { en: 2026 }
)");
        REQUIRE(table);
        const std::vector<TranslatedText>& texts = table->GetTexts();
        REQUIRE(texts.size() == 3);

        CHECK(texts[0].ID == "Finished");
        CHECK(texts[0].Note == "Shown after a race.");
        CHECK(texts[0].Translations == Words { { "en", "You finished as number {Place}." }, { "de", "Du bist Nummer {Place}." } });

        CHECK(texts[1].ID == "Continue");
        CHECK(texts[1].Note.empty());
        CHECK(texts[1].Translations == Words { { "en", "Continue" }, { "no", "" } });
        CHECK(texts[2].Translations == Words { { "en", "2026" } });
        CHECK(log.Errors.empty());
    }

    TEST_CASE("It is saved as it was loaded") {
        TempFolder folder;
        const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    Go: { Note: \"A: b\", fr: Allez, en: Go, de: Los }\n    Again: { en: \"\" }\n");
        REQUIRE(table);
        REQUIRE(AssetFile::Save(*table, folder / "Copy.thebble"));

        const Ref<TextTable> copy = AssetFile::Load<TextTable>(folder / "Copy.thebble");
        REQUIRE(copy);
        REQUIRE(copy->GetTexts().size() == 2);
        CHECK(copy->GetTexts()[0].ID == "Go");
        CHECK(copy->GetTexts()[0].Note == "A: b");
        CHECK(copy->GetTexts()[0].Translations == Words { { "fr", "Allez" }, { "en", "Go" }, { "de", "Los" } });
        CHECK(copy->GetTexts()[1].Translations == Words { { "en", "" } });
    }

    TEST_CASE("A mistake is an error with its line, and the rest of that text and the others are kept") {
        TempFolder folder;
        struct Mistake {
            const char* Text;
            Words Kept;
            const char* Problem;
        };

        const Words laps = { { "en", "Laps" } };
        const Mistake mistakes[] = {
            { "Broken: { en: Laps, de: [a] }", laps, "line 7: de of Broken is left out. Words that begin with {, [ or ! need quotes" },
            { "Broken: { en: Laps, de: {Laps} }", laps, "line 7: de of Broken is left out. Words that begin with {, [ or ! need quotes" },
            { "Broken: { en: Laps, de: }", laps, "line 7: de of Broken has no words, so it is left out. Write \"\" for an empty text" },
            { "Broken: { en: Laps, sir, de: Runden }", { { "en", "Laps" }, { "de", "Runden" } }, "line 7: sir of Broken has no words, so it is left out. Write \"\" for an empty text, and put quotes around words with a comma" },
            { "Broken: { en: Laps, de: !Los jetzt }", laps, "line 7: de of Broken is left out. Words that begin with {, [ or ! need quotes" },
            { "Broken: { en: Laps, de: !Los }", laps, "line 7: de of Broken is left out" },
            { "Broken: { en: Laps, done }", laps, "line 7: done of Broken has no words, so it is left out. Write \"\" for an empty text, and put quotes around words with a comma" },
            { "Broken: { en: Laps, de: Null }", laps, "and around the word Null" },
            { "Broken: { en: Laps, COUT: Laps }", laps, "line 7: COUT of Broken isn't a language. Did you mean Count?" },
            { "Broken: { en: Laps, Note: [a] }", laps, "line 7: Broken has a Note that isn't a text" },
            { "Broken: { en: Laps, [a]: b }", laps, "line 7: Broken has a language that isn't a word" },
            { "Broken: { en: Laps, note: For the menu }", laps, "line 7: note of Broken isn't a language. Did you mean Note?" },
            { "Broken: { en: Laps, Cuont: Laps }", laps, "line 7: Cuont of Broken isn't a language. Did you mean Count?" },
            { "Broken:\n      en: Laps\n      EN: Again", laps, "line 9: EN of Broken is there twice. The first one is used, in line 8" },
            { "Broken:\n      Note: One\n      en: Laps\n      Note: Two", laps, "line 10: Note of Broken is there twice. The first one is used, in line 8" },
            { "Broken: { en: Laps }\n    Broken: { en: Again }", laps, "line 8: Broken is there twice. The first one is used, in line 7" }
        };
        for (const Mistake& mistake : mistakes) {
            CAPTURE(mistake.Problem);
            ErrorLog log;
            const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    " + std::string(mistake.Text) + "\n    Go: { en: Go }\n");
            REQUIRE(table);
            REQUIRE(table->GetTexts().size() == 2);
            CHECK(table->GetTexts()[0].Translations == mistake.Kept);
            CHECK(table->GetTexts()[1].Translations == Words { { "en", "Go" } });
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(mistake.Problem) != std::string::npos);
            CHECK(log.Errors[0].find("Menu.thebble") != std::string::npos);
        }
    }

    TEST_CASE("After a broken first one, the second one is used") {
        TempFolder folder;
        ErrorLog log;
        const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    Go: Weiter\n    Go: { en: Go }\n    Stop:\n      de:\n      de: Halt\n    Wait: { en: }\n    Wait: { en: Wait }\n    Lost: { en: }\n    Halt: { Note: Button, en: }\n    Halt: { en: Halt }\n");
        REQUIRE(table);
        REQUIRE(table->GetTexts().size() == 5);
        CHECK(table->GetTexts()[0].Translations == Words { { "en", "Go" } });
        CHECK(table->GetTexts()[1].Translations == Words { { "de", "Halt" } });
        CHECK(table->GetTexts()[2].Translations == Words { { "en", "Wait" } });
        CHECK(table->GetTexts()[3].ID == "Lost");
        CHECK(table->GetTexts()[3].Translations.empty());
        CHECK(table->GetTexts()[4].Translations == Words { { "en", "Halt" } });

        REQUIRE(log.Errors.size() == 5);
        CHECK(log.Errors[0].find("line 7: Go needs its languages") != std::string::npos);
        CHECK(log.Errors[1].find("line 10: de of Stop has no words") != std::string::npos);
        CHECK(log.Errors[2].find("line 12: en of Wait has no words") != std::string::npos);
    }

    TEST_CASE("An unknown key beside Texts gets no hint, because Texts is there") {
        TempFolder folder;
        ErrorLog log;
        REQUIRE(LoadTable(folder, "  Colour: 3\n  Texts:\n    Go: { en: Go }\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 6: Colour isn't known in a TextTable\n") != std::string::npos);
    }

    TEST_CASE("An empty Texts doesn't take the hint away") {
        TempFolder folder;
        ErrorLog log;
        REQUIRE(LoadTable(folder, "  Texts:\n  Text:\n    Go: { en: Go }\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 7: Text isn't known in a TextTable. Did you mean Texts?") != std::string::npos);
    }

    TEST_CASE("The code of a language with a region is no typo") {
        TempFolder folder;
        ErrorLog log;
        const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    Go: { co-IT: Avanti, no-SE: Fremad }\n    Later: {}\n");
        REQUIRE(table);
        REQUIRE(table->GetTexts().size() == 2);
        CHECK(table->GetTexts()[0].Translations == Words { { "co-IT", "Avanti" }, { "no-SE", "Fremad" } });
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A text without a word as its ID or without languages is left out") {
        TempFolder folder;
        const std::pair<const char*, const char*> mistakes[] = {
            { "Broken: Weiter", "line 7: Broken needs its languages, such as { en: Continue }" },
            { "[a]: { en: Laps }", "line 7: an ID is a word" },
            { "Null: { en: Zero }", "line 7: an ID is a word. The word Null needs quotes around it" }
        };
        for (const auto& [text, problem] : mistakes) {
            CAPTURE(problem);
            ErrorLog log;
            const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    " + std::string(text) + "\n    Go: { en: Go }\n");
            REQUIRE(table);
            REQUIRE(table->GetTexts().size() == 1);
            CHECK(table->GetTexts()[0].ID == "Go");
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(problem) != std::string::npos);
        }
    }

    TEST_CASE("Words that YAML can't read refuse the table, and the error says that they need quotes") {
        TempFolder folder;
        for (const char* words : { "{Laps} laps left", "Wolves again: two of them" }) {
            CAPTURE(words);
            ErrorLog log;
            CHECK_FALSE(LoadTable(folder, "  Texts:\n    Laps:\n      en: " + std::string(words) + "\n"));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Menu.thebble") != std::string::npos);
            CHECK(log.Errors[0].find("line 8") != std::string::npos);
            CHECK(log.Errors[0].find("needs quotes around it") != std::string::npos);
        }
    }

    TEST_CASE("A table that was loaded with a mistake isn't saved, so nothing gets lost") {
        TempFolder folder;
        ErrorLog log;
        const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    Laps: { en: Laps, de: }\n");
        REQUIRE(table);
        log.Errors.clear();

        CHECK_FALSE(AssetFile::Save(*table, folder / "Copy.thebble"));
        CHECK_FALSE(std::filesystem::exists(folder / "Copy.thebble"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("can't be saved: it was loaded with mistakes") != std::string::npos);
        CHECK(log.Errors[0].find("Menu.thebble, line 7: de of Laps has no words") != std::string::npos);
    }

    TEST_CASE("Words can have forms for numbers, and Count names the value that decides") {
        TempFolder folder;
        ErrorLog log;
        const Ref<TextTable> table = LoadTable(folder, R"(  Texts:
    LapsLeft:
      Count: Laps
      pl: { Other: "{Laps} okrążenia", One: "{Laps} okrążenie", Few: "" }
      en: { Other: "{Laps} laps" }
      ja: "{Laps}"
)");
        REQUIRE(table);
        REQUIRE(AssetFile::Save(*table, folder / "Copy.thebble"));

        for (const Ref<TextTable>& loaded : { table, AssetFile::Load<TextTable>(folder / "Copy.thebble") }) {
            REQUIRE(loaded);
            CHECK(loaded->GetTexts()[0].Count == "Laps");
            CHECK(loaded->GetTexts()[0].Translations == Words {
                { "pl", "{Laps} okrążenia", { { PluralForm::One, "{Laps} okrążenie" }, { PluralForm::Few, "" } } }, { "en", "{Laps} laps" }, { "ja", "{Laps}" }
            });
        }
        CHECK(log.Errors.empty());

        std::string text;
        REQUIRE(LoadFile(folder / "Copy.thebble", text));
        CHECK(text.find("pl: {One: \"{Laps} okrążenie\", Few: \"\", Other: \"{Laps} okrążenia\"}") != std::string::npos);
    }

    TEST_CASE("A broken form is left out, and without Other the whole language") {
        TempFolder folder;
        struct Mistake {
            const char* Text;
            Words Kept;
            std::vector<const char*> Problems;
        };

        const Words laps = { { "en", "Laps" } };
        const Mistake mistakes[] = {
            { "en: { one: Lap, Other: Laps }", laps, { "line 7: one of en of Broken isn't a form for a number. Did you mean One?" } },
            { "en: { One: {Lap}, Other: Laps }", laps, { "line 7: One of en of Broken is left out. Words that begin with {, [ or ! need quotes" } },
            { "en: { One: , Other: Laps }", laps, { "line 7: One of en of Broken has no words, so it is left out" } },
            { "en: { Other: Laps, Other: Again }", laps, { "line 7: Other of en of Broken is there twice. The first one is used, in line 7" } },
            { "en: Laps, de: { One: Runde }", laps, { "line 7: de of Broken is left out. It needs Other, the words for all numbers without a form of their own" } },
            { "en: Laps, de: { One: Runde, Othr: Runden }", laps, { "Othr of de of Broken isn't a form for a number. Did you mean Other?", "de of Broken is left out. It needs Other" } },
            { "en: Laps, Count: ", laps, { "line 7: Broken needs the name of a value behind Count, such as Count: Laps" } },
            { "en: Laps, Count: [Laps]", laps, { "line 7: Broken needs the name of a value behind Count" } }
        };
        for (const Mistake& mistake : mistakes) {
            CAPTURE(mistake.Text);
            ErrorLog log;
            const Ref<TextTable> table = LoadTable(folder, "  Texts:\n    Broken: { " + std::string(mistake.Text) + " }\n");
            REQUIRE(table);
            CHECK(table->GetTexts()[0].Translations == mistake.Kept);
            REQUIRE(log.Errors.size() == mistake.Problems.size());
            for (size_t i = 0; i < mistake.Problems.size(); i++)
                CHECK(log.Errors[i].find(mistake.Problems[i]) != std::string::npos);

            CHECK_FALSE(AssetFile::Save(*table, folder / "Copy.thebble"));
        }
    }

    TEST_CASE("Without a map of texts there is no table, and an empty one is fine") {
        TempFolder folder;
        ErrorLog log;
        CHECK_FALSE(LoadTable(folder, "  Texts: [Go]\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 6") != std::string::npos);
        CHECK(log.Errors[0].find("Texts must be a map from IDs to their languages") != std::string::npos);
        log.Errors.clear();

        CHECK_FALSE(LoadTable(folder, "  Texts: [Go]\n  Texts:\n    Go: { en: Go }\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Texts must be a map from IDs to their languages") != std::string::npos);
        log.Errors.clear();

        const Ref<TextTable> second = LoadTable(folder, "  Texts:\n  Texts:\n    Go: { en: Go }\n");
        REQUIRE(second);
        CHECK(second->GetTexts().size() == 1);
        CHECK(log.Errors.empty());

        const Ref<TextTable> empty = LoadTable(folder, "  Texts:\n");
        REQUIRE(empty);
        CHECK(empty->GetTexts().empty());
        CHECK(log.Errors.empty());

        CHECK_FALSE(LoadTable(folder, "  - Texts:\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 6") != std::string::npos);
        CHECK(log.Errors[0].find("the Data of a text table must be a map with Texts in it") != std::string::npos);
        log.Errors.clear();

        const Ref<TextTable> merged = LoadTable(folder, "  Texts:\n    Go: { en: Go }\n  Texts:\n    Stop: { en: Stop }\n");
        REQUIRE(merged);
        CHECK(merged->GetTexts().size() == 1);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 8: Texts is there twice. The first one is used, in line 6") != std::string::npos);
        log.Errors.clear();

        REQUIRE(LoadTable(folder, "  Text: { Go: { en: Go } }\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("line 6: Text isn't known in a TextTable. Did you mean Texts?") != std::string::npos);
    }
}
