#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

#include <Thane.h>
#include <Dialogue/Dialogue.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    using Notes = std::map<std::string, std::string>;

    const std::string s_Header = "Thebble: 1\nType: Dialogue\nId: 2b81d0c4-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nCodeName: Smith\nData:\n";

    struct LoadedDialogue {
        TempFolder Folder;
        ErrorLog Log;
        Ref<Dialogue> Loaded;

        explicit LoadedDialogue(const std::string& data) {
            AssetTypes::RegisterEngineTypes();
            REQUIRE(SaveFile(Folder / "Smith.thebble", s_Header + data));
            Loaded = AssetFile::Load<Dialogue>(Folder / "Smith.thebble");
        }
    };

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("Dialogue") {
    TEST_CASE("It has parts with steps, and is saved as it was loaded") {
        const LoadedDialogue file("  Notes: { Box: Radio }\n  Parts:\n    Start:\n      - { By: Smith, Say: Hello, Notes: { Mood: Angry } }\n      - { Say: Come in. }\n    Shop: []\n");
        REQUIRE(file.Loaded);
        REQUIRE(AssetFile::Save(*file.Loaded, file.Folder / "Copy.thebble"));

        for (const Ref<Dialogue>& dialogue : { file.Loaded, AssetFile::Load<Dialogue>(file.Folder / "Copy.thebble") }) {
            REQUIRE(dialogue);
            CHECK(dialogue->GetNotes() == Notes { { "Box", "Radio" } });

            const auto& parts = dialogue->GetParts();
            REQUIRE(parts.size() == 2);
            CHECK(parts[0].Name == "Start");
            REQUIRE(parts[0].Steps.size() == 2);
            CHECK(parts[0].Steps[0].Notes == Notes { { "Mood", "Angry" } });
            CHECK(parts[0].Steps[1].Say == Text("Come in."));
            CHECK(parts[1].Name == "Shop");
            CHECK(parts[1].Steps.empty());
        }
        CHECK(file.Log.Errors.empty());
    }

    TEST_CASE("AssetManager writes the file again if variables are set in another order, and leaves it alone if only the words of a step are") {
        TempFolder folder;
        const std::filesystem::path path = folder / "assets/Smith.thebble";
        const auto makeText = [](const std::string& step) { return s_Header + "  Parts:\n    Start:\n      - " + step + "\n"; };
        const std::string byHand = makeText("{ Say: Hi, By: Smith, Set: { Gold: 1, Job: Done } }");

        const auto saveOver = [&](const std::string& step) {
            AssetTypes::RegisterEngineTypes();
            REQUIRE(SaveFile(path, byHand));
            REQUIRE(AssetManager::Open(folder.Path(), "raw"));
            REQUIRE(SaveFile(folder / "New.thebble", makeText(step)));
            CHECK(AssetManager::Save(AssetFile::Load<Dialogue>(folder / "New.thebble"), "Smith.thebble"));

            std::string written;
            REQUIRE(LoadFile(path, written));
            return written;
        };

        CHECK(saveOver("{ By: Smith, Say: Hi, Set: { Gold: 1, Job: Done } }") == byHand);
        const std::string saved = saveOver("{ By: Smith, Say: Hi, Set: { Job: Done, Gold: 1 } }");
        CHECK(saved.find("Job:") < saved.find("Gold:"));
        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A mistake is an error with the file and the line, and it can't be saved then") {
        const LoadedDialogue file("  Parts:\n    Start:\n      - { Say: Hello }\n      - { Saay: Come in. }\n");
        CheckOnly(file.Log, "Smith.thebble, line 10: a step is left out, because Saay isn't known in it. Did you mean Say?");
        REQUIRE(file.Loaded);
        CHECK(file.Loaded->GetParts()[0].Steps.size() == 1);
        CHECK_FALSE(AssetFile::Save(*file.Loaded, file.Folder / "Copy.thebble"));
    }

    TEST_CASE("A mistake around the steps is an error, and the rest is kept") {
        const LoadedDialogue noList("  Parts:\n    Start: []\n    Shop: { Say: Hi }\n");
        CheckOnly(noList.Log, "line 9: Shop needs a list of steps, each with a - in front of it");
        CHECK(noList.Loaded->GetParts().size() == 1);

        const LoadedDialogue twice("  Parts:\n    Start: [{ Say: First }]\n    Start: [{ Say: Second }]\n");
        CheckOnly(twice.Log, "line 9: Start is there twice. The first one is used, in line 8");
        REQUIRE(twice.Loaded->GetParts().size() == 1);
        CHECK(twice.Loaded->GetParts()[0].Steps[0].Say == Text("First"));

        const LoadedDialogue emptyFirst("  Parts:\n    Start:\n    Start: [{ Say: Second }]\n");
        CheckOnly(emptyFirst.Log, "line 8: Start needs a list of steps");
        REQUIRE(emptyFirst.Loaded->GetParts().size() == 1);
        CHECK(emptyFirst.Loaded->GetParts()[0].Steps[0].Say == Text("Second"));

        CheckOnly(LoadedDialogue("  Note: { Box: Radio }\n  Parts: { Start: [] }\n").Log, "line 7: Note isn't known in a Dialogue. Did you mean Notes?");
        CheckOnly(LoadedDialogue("  Notes: Radio\n  Parts: { Start: [] }\n").Log, "line 7: Notes are a map of words");
        CheckOnly(LoadedDialogue("  Parts: { Start: [], ~: [] }\n").Log, "line 7: an ID is a word");
    }

    TEST_CASE("Without parts that can be read there is no dialogue") {
        for (const char* data : { "  [a]\n", "  Parts: [a]\n", "  Parts:\n    Start:\n      - { Say: Wolves again: two of them }\n", "  Parts:\n    Start:\n      - { Say: Who are you? }\n" }) {
            CAPTURE(data);
            const LoadedDialogue file(data);
            CHECK_FALSE(file.Loaded);
            CHECK(file.Log.Errors.size() == 1);
        }
    }
}
