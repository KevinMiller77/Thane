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
            project.Add("Gate.thebble", "Dialogue", "  Parts:\n    Start:\n      - Say: { ID: Hello }\n      - Say: { ID: Bye }\n");
            const Checked checked = project.Check();
            CHECK(checked.Problems >= 1);
            CHECK_FALSE(Checked::HasIn(checked.Errors, "no text table has the ID"));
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
}
