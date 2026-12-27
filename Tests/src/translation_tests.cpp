#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Commands.h>
#include <Core/ProjectSettings.h>
#include <Spreadsheet.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    constexpr char s_German[] = "German.csv";

    struct Camp {
        Camp() {
            AssetTypes::RegisterEngineTypes();

            ProjectSettings settings;
            settings.Name = "Camp";
            settings.RawFolder = "raw";
            settings.Languages = { { "en", "English" }, { "de", "Deutsch" }, { "pl", "Polski" } };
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

        TempFolder Folder;

    private:
        fs::path m_Before = fs::current_path();
    };
}

TEST_SUITE("Translation") {
    TEST_CASE("A spreadsheet has each text once: those of the tables, then those that only stand beside words") {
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
    }

    TEST_CASE("A text with forms has a row for each form of that language") {
        const Camp camp;
        camp.AddTexts("    Laps: { Count: Laps, en: { One: A lap, Other: \"{Laps} laps\" } }\n");
        REQUIRE(Commands::WriteTexts("pl", s_German));
        const SpreadsheetRows rows = camp.ReadRows();
        REQUIRE(rows.size() == 5);
        CHECK(rows[1] == std::vector<std::string> { "Laps", "One", "", "A lap", "" });
        CHECK(rows[2] == std::vector<std::string> { "Laps", "Few", "", "{Laps} laps", "" });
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

    TEST_CASE("A language that isn't there and the main one are refused") {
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
    }
}
