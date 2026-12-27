#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <Asset/AssetTypes.h>
#include <ProjectCheck.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    struct Checked {
        size_t Problems = 0;
        std::vector<std::string> Errors;
        std::vector<std::string> Warnings;

        bool HasOnlyError(const std::string& text) const { return Problems == 1 && Warnings.empty() && HasIn(Errors, text); }
        bool HasOnlyWarning(const std::string& text) const { return Problems == 0 && Warnings.size() == 1 && HasIn(Warnings, text); }

        static bool HasIn(const std::vector<std::string>& lines, const std::string& text) {
            return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
        }
    };

    struct Project {
        Project() {
            AssetTypes::RegisterEngineTypes();
            Settings.Name = "Camp";
            Settings.Folder = Folder.Path();
            Settings.RawFolder = "raw";
            Settings.Languages = { { "en", "English" }, { "de", "Deutsch" } };

            Add("Start.thicket", "Scene", "  Entities: []\n");
            Settings.StartScene = GUID::FromString(MakeID(1));
        }

        static std::string MakeID(int number) { return "11111111-1111-4111-8111-11111111111" + std::to_string(number); }

        void Add(const std::string& name, const std::string& type, const std::string& data) {
            const std::string header = "Thebble: 1\nType: " + type + "\nId: " + MakeID(++m_Count) + "\nTypeVersion: 1\nData:\n";
            REQUIRE(SaveFile(Folder / ("assets/" + name), header + data));
        }

        void AddTexts(const std::string& name, const std::string& texts) { Add(name, "TextTable", "  Texts:\n" + texts); }

        Checked Check() const {
            const ErrorLog errors;
            const WarningLog warnings;
            const size_t problems = CountProblems(Settings);
            return { problems, errors.Errors, warnings.Warnings };
        }

        TempFolder Folder;
        ProjectSettings Settings;

    private:
        int m_Count = 0;
    };
}

TEST_SUITE("TextCheck") {
    TEST_CASE("A project whose texts are all there has no problems") {
        Project project;
        project.AddTexts("Texts.thebble", "    Hi: { en: Hi, de: Hallo }\n    Gate: { de: Halt! }\n    Board: { de: Hallo }\n    Sword: { de: Schwert }\n    LapsLeft: { Count: Laps, en: { One: A lap, Other: \"{Laps:0} laps\" }, de: { One: \"{Laps} Runde\", Other: \"{Laps} Runden\" } }\n");
        project.Add("Town.thicket", "Scene", "  Entities:\n    - Components:\n        Text: { Text: { ID: Hi } }\n");
        project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - { Say: { ID: Gate, Text: Halt! } }\n      - Say: Without an ID\n");
        project.Add("Path.thicket", "Scene", "  Entities:\n    - Components:\n        Sign: { Words: { ID: Board, Text: Hello } }\n");
        project.Add("Items.thebble", "DataTable", "  Row: Item\n  Rows:\n    Sword: { Name: { ID: Sword, Text: Sword } }\n");

        const Checked checked = project.Check();
        CHECK(checked.Problems == 0);
        CHECK(checked.Warnings.empty());
    }

    TEST_CASE("An ID that isn't there is found in every place of a dialogue and in a scene, with its line") {
        const char* steps[] = {
            "- Say: { ID: Hallo }", "- Answers: [{ Say: { ID: Hallo } }]", "- Answers: [{ Say: No, If: { Gold: 3 }, Reason: { ID: Hallo } }]",
            "- { If: { Gold: 3 }, Then: [{ Say: Yes }], Else: [{ Say: { ID: Hallo } }] }", "- OneOf: [{ Say: A }, [{ Say: { ID: Hallo } }]]", "- Say: { Text: \"{Who}\", Values: { Who: { ID: Hallo } } }"
        };
        for (const char* step : steps) {
            CAPTURE(step);
            Project project;
            project.AddTexts("Texts.thebble", "    Hello: { en: Hi, de: Hallo }\n");
            project.Add("Gate.thebble", "Dialogue", std::string("  Parts:\n    Start:\n      ") + step + "\n");
            CHECK(project.Check().HasOnlyError("Gate.thebble, line 8: no text table has the ID Hallo. Did you mean Hello?"));
        }

        Project project;
        project.Add("Town.thicket", "Scene", "  Entities:\n    - Children:\n        - Components:\n            Text: { Text: { ID: Hallo } }\n");
        CHECK(project.Check().HasOnlyError("Town.thicket, line 9: no text table has the ID Hallo"));
    }

    TEST_CASE("Of a table that can't be read only that is told, and not each ID that may be in it") {
        for (const char* texts : { "    Hello: { en: \"Hi }\n", "    - Hello\n" }) {
            CAPTURE(texts);
            Project project;
            project.AddTexts("Texts.thebble", texts);
            project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hello }\n      - Say: { ID: Bye, Text: Bye }\n");
            const Checked checked = project.Check();
            CHECK(checked.Problems >= 1);
            CHECK_FALSE(Checked::HasIn(checked.Errors, "no text table has the ID"));
            CHECK_FALSE(Checked::HasIn(checked.Warnings, "without words"));
        }
    }

    TEST_CASE("A table that the asset list leaves out counts as one that can't be read") {
        const std::string table = "Thebble: 1\nType: TextTable\nId: " + Project::MakeID(9) + "\nTypeVersion: 1\nData:\n  Texts:\n    Hello: { en: Hi }\n";
        Project project;
        project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hello }\n");
        REQUIRE(SaveFile(project.Folder / "assets/Texts.thebble", "<<<<<<< HEAD\n" + table));
        const Checked checked = project.Check();
        CHECK(checked.Problems >= 1);
        CHECK_FALSE(Checked::HasIn(checked.Errors, "no text table has the ID"));
    }

    TEST_CASE("A row or a component of the game uses a text also if it has only its ID") {
        const std::pair<const char*, const char*> users[] = {
            { "DataTable", "  Row: Tire\n  Rows:\n    Soft: { Name: { ID: Tires.Soft } }\n" },
            { "Scene", "  Entities:\n    - Components:\n        Sign: { Words: { ID: Tires.Soft } }\n" }
        };
        for (const auto& [type, data] : users) {
            CAPTURE(type);
            Project project;
            project.AddTexts("Texts.thebble", "    Tires.Soft: { de: Weich }\n");
            project.Add(type == std::string("Scene") ? "Pit.thicket" : "Pit.thebble", type, data);
            CHECK(project.Check().HasOnlyError("Texts without words in en, the main language: 1. They are Tires.Soft"));
        }
    }

    TEST_CASE("Main words in a table and beside the ID are a warning") {
        Project project;
        project.AddTexts("Texts.thebble", "    Hi: { en: Hi, de: Hallo }\n");
        project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hi, Text: Hey }\n      - Say: { ID: Hi, Text: Hey }\n");
        CHECK(project.Check().HasOnlyWarning("Gate.thebble, line 8: Hi has words in en beside its ID and also in Texts.thebble. Those beside the ID are used"));
    }

    TEST_CASE("What a dialogue itself has wrong is a problem, and names that only the game knows aren't") {
        const std::pair<const char*, const char*> wrong[] = {
            { "  Partss: { Start: [{ Say: Hi }] }\n", "line 6: Partss isn't known in a Dialogue. Did you mean Parts?" },
            { "  Parts:\n    Start: [{ Say: Hi }]\n    Shop: Hi\n", "line 8: Shop needs a list of steps" },
            { "  Parts:\n    Start: [{ Say: Hi }]\n    Start: [{ Say: Hi }]\n", "line 8: Start is there twice" },
            { "  Notes: Hi\n  Parts: { Start: [{ Say: Hi }] }\n", "Gate.thebble, line 6: Notes" },
            { "  RemembersLines: maybe\n  Parts: { Start: [{ Say: Hi }] }\n", "line 6: RemembersLines is true or false" },
            { "  Parts:\n    Begin: [{ Say: Hi }]\n", "line 7: there is no part Start, and a dialogue begins with it" },
            { "  Parts:\n    Start:\n      - { Say: Hi, If: { Gold: 3 } }\n      - { Seconds: 3 }\n", "Gate.thebble, line 9: a step is left out, because it does nothing" },
            { "  Parts:\n    Start:\n      - { Say: Hi, JumpTo: Shopp }\n    Shop: [{ Say: Hi }]\n", "line 8: there is no part Shopp, so the talk ends there. Did you mean Shop?" },
            { "  Parts:\n    Start:\n      - { Answers: [{ Say: Hi, Then: [{ OneOf: [[{ Visit: Shopp }]] }] }] }\n    Shop: [{ Say: Hi }]\n", "there is no part Shopp" }
        };
        for (const auto& [data, problem] : wrong) {
            CAPTURE(data);
            Project project;
            project.Add("Gate.thebble", "Dialogue", data);
            CHECK(project.Check().HasOnlyError(problem));
        }

        Project project;
        project.Add("Cast.thebble", "DataTable", "  Row: Speaker\n  Rows: { Smith: {} }\n");
        project.Add("Shop.thebble", "Dialogue", "  Parts: { Start: [{ Say: Hi }] }\n");
        project.Add("Gate.thebble", "Dialogue", "  Speakers: " + Project::MakeID(2) + "\n  Parts:\n    Start:\n      - { By: Nobody, Say: Hi, Set: { Gold: 3 } }\n      - { JumpTo: { Dialogue: " + Project::MakeID(3) + ", Part: Other } }\n");
        const Checked checked = project.Check();
        CHECK(checked.Problems == 0);
        CHECK(checked.Warnings.empty());
    }

    TEST_CASE("Texts that miss a language are listed, and the main one is a problem") {
        Project project;
        project.AddTexts("Texts.thebble", "    Hi: { en: Hi }\n    Bye: { en: Bye, de: Ciao }\n    Yes: { en: \"Yes\", DE: Ja }\n");
        project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Gate, Text: Halt! }\n");
        CHECK(project.Check().HasOnlyWarning("Texts without words in de: 2. They are Hi, Gate"));

        Project broken;
        broken.AddTexts("Texts.thebble", "    Hi: { de: Hallo }\n");
        CHECK(broken.Check().HasOnlyWarning("Texts that no scene, dialogue or row uses any more, without words in en: 1. They are Hi."));

        broken.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hi }\n");
        CHECK(broken.Check().HasOnlyError("Texts without words in en, the main language: 1. They are Hi"));
    }

    TEST_CASE("A value that one language has and another one doesn't is a warning, in all forms together") {
        const auto check = [](const std::string& text) {
            Project project;
            project.AddTexts("Texts.thebble", "    Won: " + text + "\n");
            return project.Check();
        };
        CHECK(check("{ en: \"Number {Place}\", de: Gewonnen }").HasOnlyWarning("Won in Texts.thebble has {Place} in en, but not in de"));
        CHECK(check("{ en: Won, de: \"Nummer {Platz:0}\" }").HasOnlyWarning("Won in Texts.thebble has {Platz} in de, but not in en"));
        CHECK(check("{ en: \"{{Place}\", de: \"{Laps}\" }").HasOnlyWarning("{Laps} in de"));
        CHECK(check("{ Count: Laps, en: { One: A lap, Other: \"{Laps} laps\" }, de: \"{Laps}\" }").Warnings.empty());
    }

    TEST_CASE("One ID in two tables, or with different words beside it, is a problem that names both") {
        Project project;
        project.AddTexts("A.thebble", "    Hi: { en: Hi, de: Hallo }\n");
        project.AddTexts("B.thebble", "    Hi: { en: Hi, de: Hallo }\n");
        CHECK(project.Check().HasOnlyError("Hi is in A.thebble and again in B.thebble. The first one is used"));

        Project words;
        words.AddTexts("A.thebble", "    Hi: { de: Hallo }\n");
        words.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hi, Text: Hi }\n      - Say: { ID: Hi, Text: Hi }\n      - Say: { ID: Hi, Text: Hey }\n");
        CHECK(words.Check().HasOnlyError("Two texts have the ID Hi and different words: \"Hi\" in Gate.thebble, line 8, and \"Hey\" in Gate.thebble, line 10"));
    }

    TEST_CASE("A language that the project doesn't have is one warning for each table") {
        Project project;
        project.AddTexts("Texts.thebble", "    Hi: { en: Hi, de: Hallo, dee: Hallo }\n    Bye: { en: Bye, de: Ciao, dee: Ciao }\n");
        CHECK(project.Check().HasOnlyWarning("Texts.thebble has words in dee, which isn't a language of the project. Did you mean de?"));
    }
}
