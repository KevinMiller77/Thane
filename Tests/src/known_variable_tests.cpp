#include <doctest/doctest.h>

#include <optional>
#include <string>

#include <Thane.h>
#include <Storage/KnownVariables.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Gold );
    Str( Cave );
    Str( Lake );

    struct Project {
        TempFolder Folder;

        explicit Project(const std::string& rows) {
            AssetTypes::RegisterEngineTypes();
            const std::string header = "Thebble: 1\nType: DataTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n  Row: KnownVariable\n  Rows:\n";
            REQUIRE(SaveFile(Folder / "assets/Facts.thebble", header + rows));
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        ~Project() {
            AssetManager::Open(Folder / "missing", "raw");
            Storage::Shutdown();
        }
    };

    std::optional<Variables::Value> Read(const std::string& name, const std::string& scene = "") {
        return KnownVariables::GetValue(name, scene);
    }

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("KnownVariable") {
    TEST_CASE("One that was never set has its default, of each kind") {
        Project project("    Gold: { Default: 3 }\n    PitStop: { Default: false }\n    Job.Wolves: { Default: Open }\n    BestLap: { Default: 0.0 }\n    Code: { Default: \"12\" }\n    Place: { Default: [1, 2] }\n    Spot: { Default: [1, 2, 3] }\n");
        ErrorLog log;
        CHECK(Read(Str::Gold) == Variables::Value(3));
        CHECK(Read("PitStop") == Variables::Value(false));
        CHECK(Read("Job.Wolves") == Variables::Value(std::string("Open")));
        CHECK(Read("BestLap") == Variables::Value(0.0f));
        CHECK(Read("Code") == Variables::Value(std::string("12")));
        CHECK(Read("Place") == Variables::Value(Vec2f(1.0f, 2.0f)));
        CHECK(Read("Spot") == Variables::Value(Vec3f(1.0f, 2.0f, 3.0f)));

        CHECK_FALSE(Read("Gld"));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("It is read from its home, and a file names only what is different") {
        Project project("    Gold: { Default: 0 }\n    BestLap: { Default: 0.0, Home: { Lifetime: Profile } }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n    Door: { Default: false, Home: { Reach: ThisScene, Lifetime: Run } }\n");
        Storage::GetForScene(Str::Cave, Lifetime::Run).GetValues().Set("Door", true);
        Storage::GetForScene(Str::Lake, Lifetime::Playthrough).GetValues().Set("Door", true);
        Storage::Get(Lifetime::Run).GetValues().Set(Str::Gold, 1);
        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, 2);
        Storage::Get(Lifetime::Playthrough).GetValues().Set("BestLap", 80.0f);
        Storage::Get(Lifetime::Profile).GetValues().Set("BestLap", 70.0f);
        Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues().Set("Lever", true);

        ErrorLog log;
        CHECK(Read(Str::Gold, Str::Cave) == Variables::Value(2));
        CHECK(Read("BestLap") == Variables::Value(70.0f));
        CHECK(Read("Lever", Str::Cave) == Variables::Value(true));
        CHECK(Read("Lever", Str::Lake) == Variables::Value(false));
        CHECK(Read("Door", Str::Cave) == Variables::Value(true));
        CHECK(Read("Door", Str::Lake) == Variables::Value(false));
        CHECK(Read("Lever") == Variables::Value(false));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Without a scene, one of this scene is read from the active one") {
        Project project("    Lever: { Default: false, Home: { Reach: ThisScene } }\n");
        Scenes::Use({ { Str::Cave, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
        Scenes::Start();
        Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues().Set("Lever", true);

        CHECK(Read("Lever") == Variables::Value(true));
        Scenes::Shutdown();
    }

    TEST_CASE("A stored value of another kind is one error, and gives the default. A whole number is a number too") {
        Project project("    Gold: { Default: 3 }\n    BestLap: { Default: 0.0 }\n");
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();
        values.Set(Str::Gold, "many");
        values.Set("BestLap", 70);

        ErrorLog log;
        for (int i = 0; i < 2; i++) {
            CHECK(Read(Str::Gold) == Variables::Value(3));
            CHECK(Read("BestLap") == Variables::Value(70.0f));
        }
        CheckOnly(log, "The value Gold is a text, but it is listed as a whole number, so files read its default");
    }

    TEST_CASE("A stored number without a fraction is a whole one, and 1.5 is an error") {
        Project project("    Gold: { Default: 3 }\n    Laps: { Default: 3 }\n");
        ErrorLog log;
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();
        values.Set(Str::Gold, 5.0f);
        values.Set("Laps", 1.5f);

        CHECK(Read(Str::Gold) == Variables::Value(5));
        CHECK(Read("Laps") == Variables::Value(3));
        CheckOnly(log, "The value Laps is a number, but it is listed as a whole number");
    }

    TEST_CASE("A mistake in the list is an error with its row and line") {
        for (const auto& [row, expected] : std::vector<std::pair<std::string, std::string>> {
            { "{}", "Facts.thebble.Gold (line 8) needs a Default" },
            { "{ Default: ~ }", "Facts.thebble.Gold (line 8) needs a Default" },
            { "{ Default: { a: b } }", "Facts.thebble.Gold (line 8) needs a Default" },
            { "{ Default: [a, b], Home: { Lifetime: Profile } }", "Facts.thebble.Gold (line 8) needs a Default" },
            { "{ Default: 1, Hoem: {} }", "Facts.thebble.Gold has no field \"Hoem\" (line 8). Did you mean Home?" },
            { "{ Default: 1, Home: { Reach: ThisScen } }", "Facts.thebble.Gold.Home.Reach: Thane::Reach has no value \"ThisScen\"" } }) {
            CAPTURE(row);
            Project project("    Gold: " + row + "\n    Laps: { Default: 5 }\n");
            ErrorLog log;
            CHECK(Read("Laps") == Variables::Value(5));

            const bool hasDefault = row.find("Default: 1") != std::string::npos;
            CHECK(Read(Str::Gold).has_value() == hasDefault);
            CheckOnly(log, expected);
        }
    }

    TEST_CASE("One made in code comes back as it was") {
        const KnownVariable gold { .Default = 5, .Home = { Reach::ThisScene, Lifetime::Run } };
        KnownVariable loaded;
        LoadValue(SaveValue(gold), loaded);
        CHECK(loaded.Default == gold.Default);
        CHECK(loaded.Home == gold.Home);
    }
}
