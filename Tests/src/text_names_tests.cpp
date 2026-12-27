#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Commands.h>
#include <Core/ProjectSettings.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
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

        std::string ReadGate() const {
            const std::string contents = Read("assets/Gate.thebble");
            return contents.substr(contents.find("  Parts:\n") + 9);
        }

        TempFolder Folder;

    private:
        fs::path m_Before = fs::current_path();
    };
}

TEST_SUITE("TextNames") {
    TEST_CASE("Each line, answer and reason gets an ID, and the rest of the file stays as it is") {
        const Camp camp;
        camp.AddGate(
            "    # The gate is closed\n"
            "    Start:\n"
            "      - { By: Guard, Say: Halt! , Once: Run }  # He shouts\n"
            "      - Say: \"Who: \\\"you\\\"?\"\n"
            "      - Say: 'It''s late, {Name}'\n"
            "      - Say: { Text: \"{Gold} coins\", Values: { Gold: 3 } }\n"
            "      - Say: { ID: Known }\n"
            "      - Answers:\n"
            "          - { Say: Größe, If: { Gold: 3 }, Reason: Too poor, Then: [{ Say: Wait }] }\n"
            "    Shop: [{ OneOf: [{ Say: A }, [{ Say: B }]] }]\n");
        REQUIRE(Commands::NameTexts());
        const std::string named =
            "    # The gate is closed\n"
            "    Start:\n"
            "      - { By: Guard, Say: { ID: Gate.Start.1, Text: \"Halt!\" } , Once: Run }  # He shouts\n"
            "      - Say: { ID: Gate.Start.2, Text: \"Who: \\\"you\\\"?\" }\n"
            "      - Say: { ID: Gate.Start.3, Text: 'It''s late, {Name}' }\n"
            "      - Say: { ID: Gate.Start.4, Text: \"{Gold} coins\", Values: { Gold: 3 } }\n"
            "      - Say: { ID: Known }\n"
            "      - Answers:\n"
            "          - { Say: { ID: Gate.Start.5, Text: \"Größe\" }, If: { Gold: 3 }, Reason: { ID: Gate.Start.6, Text: \"Too poor\" }, Then: [{ Say: { ID: Gate.Start.7, Text: \"Wait\" } }] }\n"
            "    Shop: [{ OneOf: [{ Say: { ID: Gate.Shop.1, Text: \"A\" } }, [{ Say: { ID: Gate.Shop.2, Text: \"B\" } }]] }]\n";
        CHECK(camp.ReadGate() == named);

        REQUIRE(Commands::NameTexts());
        CHECK(camp.ReadGate() == named);
    }

    TEST_CASE("A new line gets a number that was never used, also if only a table still has it") {
        const Camp camp;
        camp.AddTexts("    Gate.Start.4: { de: Alt }\n");
        camp.AddGate("    Start:\n      - Say: New\n      - Say: { ID: Gate.Start.2, Text: Old }\n");
        REQUIRE(Commands::NameTexts());
        CHECK(camp.ReadGate() == "    Start:\n      - Say: { ID: Gate.Start.5, Text: \"New\" }\n      - Say: { ID: Gate.Start.2, Text: Old }\n");
    }

    TEST_CASE("Fields on lines of their own get the ID above them") {
        const Camp camp;
        camp.AddGate("    Start:\n      - Say:\n          Text: Hi\n          Values: { Gold: 3 }\n");
        REQUIRE(Commands::NameTexts());
        CHECK(camp.ReadGate() == "    Start:\n      - Say:\n          ID: Gate.Start.1\n          Text: Hi\n          Values: { Gold: 3 }\n");
    }

    TEST_CASE("Windows' line ends stay, and a name with other letters gets quotes") {
        const Camp camp;
        const std::string start = Camp::MakeStart("Tor für Zoë", "Dialogue", '2') + "  Parts:\n    Start:\n      - Say:\n          Text: Hi\n      - Say: Ho\n";
        const auto withWindowsEnds = [](std::string text) {
            for (size_t i = text.find('\n'); i != std::string::npos; i = text.find('\n', i + 2))
                text.replace(i, 1, "\r\n");
            return text;
        };
        camp.Save("assets/Gate.thebble", withWindowsEnds(start));
        REQUIRE(Commands::NameTexts());

        const std::string contents = camp.Read("assets/Gate.thebble");
        CHECK(contents.ends_with("      - Say:\r\n          ID: \"Tor für Zoë.Start.1\"\r\n          Text: Hi\r\n      - Say: { ID: \"Tor für Zoë.Start.2\", Text: \"Ho\" }\r\n"));
    }

    TEST_CASE("While a text table can't be read as a whole no line gets an ID, because that table may have it") {
        const std::string start = Camp::MakeStart("Texts", "TextTable", '1'), texts = "  Texts:\n    Gate.Start.1: { de: Alt }\n";
        const std::string wrong[] = {
            start + "  Texts:\n    Gate.Start.1: { de: \"Alt }\n",
            start + "  Textss:\n    Gate.Start.1: { de: Alt }\n",
            start + "  Texts:\n    Gate.Start.1: Alt\n",
            "<<<<<<< HEAD\n" + start + texts,
            Camp::MakeStart("Copy", "TextTable", '2') + texts
        };
        for (const std::string& table : wrong) {
            CAPTURE(table);
            const Camp camp;
            camp.Save("assets/Texts.thebble", table);
            camp.AddGate("    Start:\n      - Say: New\n");
            const ErrorLog log;
            CHECK_FALSE(Commands::NameTexts());
            CHECK(camp.ReadGate() == "    Start:\n      - Say: New\n");
            CHECK(log.Errors.back().find("Correct that file first") != std::string::npos);
        }
    }

    TEST_CASE("A dialogue that is left out of the assets is a problem, and the others get their IDs") {
        const Camp camp;
        const std::string shop = "<<<<<<< HEAD\n" + Camp::MakeStart("Shop", "Dialogue", '3') + "  Parts:\n    Start:\n      - Say: Welcome\n";
        camp.Save("assets/Shop.thebble", shop);
        camp.AddGate("    Start:\n      - Say: Hi\n");

        const ErrorLog log;
        CHECK_FALSE(Commands::NameTexts());
        REQUIRE_FALSE(log.Errors.empty());
        CHECK(log.Errors.back().find("Shop.thebble can't be read, so nothing in it gets an ID") != std::string::npos);
        CHECK(camp.Read("assets/Shop.thebble") == shop);
        CHECK(camp.ReadGate() == "    Start:\n      - Say: { ID: Gate.Start.1, Text: \"Hi\" }\n");
    }

    TEST_CASE("A file that can't be changed safely, or has a mistake, stays as it is and says why") {
        const std::pair<const char*, const char*> wrong[] = {
            { "    Start:\n      - Say: Hi\n      - Say: Over two\n          lines\n", "line 10: these words need quotes" },
            { "    Start:\n      - Say: Hi\n      - Say: |\n          Hi\n", "line 10: these words need quotes" },
            { "    Start:\n      - Say: Hi\n      - { Say: Hi, Iff: 3 }\n", "Gate.thebble has mistakes, so nothing in this file gets an ID" }
        };
        for (const auto& [parts, problem] : wrong) {
            CAPTURE(parts);
            const Camp camp;
            camp.AddGate(parts);
            const ErrorLog log;
            CHECK_FALSE(Commands::NameTexts());
            CHECK(camp.ReadGate() == parts);
            REQUIRE_FALSE(log.Errors.empty());
            CHECK(log.Errors.back().find(problem) != std::string::npos);
        }
    }

    TEST_CASE("What only the game knows, and a part that isn't there yet, stop nothing") {
        const Camp camp;
        camp.AddGate("    Start:\n      - { Say: Hi, If: { LapsLeft: 3 }, JumpTo: Shop }\n");
        const ErrorLog log;
        CHECK(Commands::NameTexts());
        CHECK(camp.ReadGate() == "    Start:\n      - { Say: { ID: Gate.Start.1, Text: \"Hi\" }, If: { LapsLeft: 3 }, JumpTo: Shop }\n");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("there is no part Shop") != std::string::npos);
    }
}
