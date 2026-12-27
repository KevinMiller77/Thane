#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include <Thane.h>
#include <Storage/KnownVariables.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace Facts {
    struct Purse {
        Purse() { Storage::Get(Lifetime::Playthrough).GetValues().Set("Gold", 5); }

        void Save(YAML::Node& data) const {}
        void Load(const YAML::Node& data) {}
    };
}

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
        CHECK(KnownVariables::GetDefaults().size() == 7);
        CHECK(KnownVariables::GetDefaults().at(Str::Gold) == Variables::Value(3));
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

    TEST_CASE("A file sets one and adds to it in its home, and does nothing with a wrong name or kind") {
        Project project("    Gold: { Default: 3 }\n    BestLap: { Default: 0.5, Home: { Lifetime: Profile } }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n    Job: { Default: Open }\n    Broken: {}\n");
        KnownVariables::GetDefaults();
        const ErrorLog log;

        KnownVariables::AddToValue(Str::Gold, "", -20);
        CHECK(Read(Str::Gold) == Variables::Value(-17));
        KnownVariables::SetValue(Str::Gold, "", 5.0f);
        CHECK(Read(Str::Gold) == Variables::Value(5));
        KnownVariables::AddToValue(Str::Gold, "", 2147483647);
        CHECK(Read(Str::Gold) == Variables::Value(2147483647));
        KnownVariables::SetValue(Str::Gold, "", -2147483647);
        KnownVariables::AddToValue(Str::Gold, "", -20);
        CHECK(Read(Str::Gold) == Variables::Value(-2147483647 - 1));

        KnownVariables::AddToValue("BestLap", "", 1);
        CHECK(Storage::Get(Lifetime::Profile).GetValues().Get("BestLap", 0.0f) == 1.5f);
        KnownVariables::SetValue("Lever", Str::Cave, true);
        CHECK(Read("Lever", Str::Cave) == Variables::Value(true));
        CHECK(Read("Lever", Str::Lake) == Variables::Value(false));

        const WarningLog warnings;
        for (int i = 0; i < 2; i++)
            KnownVariables::SetValue("Lever", "", true);
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Lever belongs to a scene, but none is active, so it isn't set") != std::string::npos);
        CHECK_FALSE(Storage::Get(Lifetime::Playthrough).GetValues().Has("Lever"));

        KnownVariables::SetValue("Job", "", 5);
        KnownVariables::AddToValue("Job", "", 5);
        KnownVariables::AddToValue("Broken", "", 5);
        KnownVariables::SetValue("Silver", "", 5);
        CHECK(Read("Job") == Variables::Value(std::string("Open")));
        CHECK_FALSE(Storage::Get(Lifetime::Playthrough).GetValues().Has("Silver"));
        CHECK_FALSE(Storage::Get(Lifetime::Playthrough).GetValues().Has("Broken"));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A stored value of another kind is one error, and gives the default. A whole number is a number too") {
        Project project("    Gold: { Default: 3 }\n    BestLap: { Default: 0.0 }\n");
        ErrorLog log;
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();
        values.Set(Str::Gold, "many");
        values.Set("BestLap", 70);

        for (int i = 0; i < 2; i++) {
            CHECK(Read(Str::Gold) == Variables::Value(3));
            CHECK(Read("BestLap") == Variables::Value(70.0f));
        }
        CheckOnly(log, "The value Gold is a text, but it is listed as a whole number, so files read its default");
    }

    TEST_CASE("A game without a list has no known names, and that is no error") {
        ErrorLog log;
        CHECK(KnownVariables::GetDefaults().empty());
        CHECK_FALSE(Read(Str::Gold));
        CHECK(log.Errors.empty());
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

    TEST_CASE("A change is sent with the name, and only if the value is another one") {
        Project project("    Gold: { Default: 0 }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n");
        std::string changed;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) { changed += change.Name + " "; });
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();

        values.Set(Str::Gold, 0);
        values.Set("Silver", 5);
        CHECK(changed.empty());

        values.Set(Str::Gold, 5);
        values.Set(Str::Gold, 5);
        CHECK(changed == "Gold ");

        values.Remove(Str::Gold);
        values.Remove(Str::Gold);
        CHECK(changed == "Gold Gold ");

        Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues().Set("Lever", true);
        CHECK(changed == "Gold Gold Lever ");
    }

    TEST_CASE("The new value is there when the change is heard, and can be changed again") {
        Project project("    Gold: { Default: 0 }\n");
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();
        int heard = 0;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) {
            heard++;
            values.Set(Str::Gold, std::min(values.Get(Str::Gold, 0) + 1, 3));
        });

        values.Set(Str::Gold, 1);
        CHECK(values.Get(Str::Gold, 0) == 3);
        CHECK(heard == 3);
    }

    TEST_CASE("A listener can remove the value, reset or restore the storage, and stop listening") {
        Project project("    Gold: { Default: 0 }\n    Laps: { Default: 0 }\n");
        Variables& values = Storage::Get(Lifetime::Playthrough).GetValues();
        values.Set("Laps", 2);
        const StorageSnapshot snapshot = Storage::TakeSnapshot(Lifetime::Playthrough);

        const std::pair<std::function<void()>, const char*> reactions[] = {
            { [&] { values.Remove(Str::Gold); }, "Gold Gold " },
            { [] { Storage::Reset(Lifetime::Playthrough); }, "Gold Gold Laps " },
            { [&] { Storage::Restore(snapshot); }, "Gold Gold " },
        };
        for (const auto& [react, expected] : reactions) {
            values.Set("Laps", 2);

            std::string heard;
            bool hasReacted = false;
            const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) {
                heard += change.Name + " ";
                if (!std::exchange(hasReacted, true))
                    react();
            });
            values.Set(Str::Gold, 5);
            CHECK(heard == expected);
            CHECK(values.Get(Str::Gold, 0) == 0);
        }

        int heard = 0;
        Listener once;
        once = Events::Listen<VariableChanged>([&](const VariableChanged&) {
            once.Stop();
            heard++;
        });
        values.Set(Str::Gold, 5);
        values.Set(Str::Gold, 6);
        CHECK(heard == 1);
    }

    TEST_CASE("A part that sets a value while it is reset sends nothing before everything is in place") {
        Project project("    Gold: { Default: 0 }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n");
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        Variables& cave = Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues();
        storage.GetPart<Facts::Purse>();
        storage.GetValues().Set(Str::Gold, 1);
        cave.Set("Lever", true);

        std::string heard;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) {
            heard += change.Name + (cave.Get("Lever", false) ? "+ " : "- ");
        });
        Storage::Reset(Lifetime::Playthrough);
        CHECK(heard == "Gold- Lever- ");
        CHECK(Read(Str::Gold) == Variables::Value(5));
    }

    TEST_CASE("A reset and a load send each value that is different then, once everything is in place") {
        Project project("    Gold: { Default: 0 }\n    Laps: { Default: 0 }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n");
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        Variables& cave = Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues();
        storage.GetValues().Set(Str::Gold, 1);
        storage.GetValues().Set("Laps", 2);
        cave.Set("Lever", true);
        const StorageSnapshot snapshot = Storage::TakeSnapshot(Lifetime::Playthrough);
        const YAML::Node saved = storage.Save();

        std::string heard;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) {
            heard += change.Name + (cave.Get("Lever", false) ? "+ " : "- ");
        });

        Storage::Reset(Lifetime::Playthrough);
        CHECK(heard == "Gold- Laps- Lever- ");
        Storage::Reset(Lifetime::Playthrough);
        CHECK(heard == "Gold- Laps- Lever- ");

        heard.clear();
        storage.GetValues().Set("Laps", 2);
        heard.clear();
        Storage::Restore(snapshot);
        CHECK(heard == "Gold+ Lever+ ");

        heard.clear();
        storage.Reset();
        CHECK(heard == "Gold+ Laps+ ");

        heard.clear();
        REQUIRE(storage.Load(saved));
        CHECK(heard == "Gold+ Laps+ ");
        storage.GetValues().Set(Str::Gold, 7);
        CHECK(heard == "Gold+ Laps+ Gold+ ");
    }

    TEST_CASE("A change says which scene it is about, also when several are reset") {
        Project project("    Gold: { Default: 0 }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n");
        std::string heard;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) { heard += change.Name + ":" + change.SceneName + " "; });

        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, 1);
        for (const char* scene : { Str::Lake, Str::Cave })
            Storage::GetForScene(scene, Lifetime::Playthrough).GetValues().Set("Lever", true);
        CHECK(heard == "Gold: Lever:Lake Lever:Cave ");

        heard.clear();
        Storage::GetForScene(Str::Lake, Lifetime::Playthrough).Reset();
        CHECK(heard == "Lever:Lake ");

        Storage::GetForScene(Str::Lake, Lifetime::Playthrough).GetValues().Set("Lever", true);
        heard.clear();
        Storage::Reset(Lifetime::Playthrough);
        CHECK(heard == "Gold: Lever:Cave Lever:Lake ");
    }

    TEST_CASE("When a scene is entered a reset sends nothing, but one before it does") {
        Project project("    Gold: { Default: 0 }\n");
        Scenes::Use({ { Str::Cave, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
        Scenes::Start();
        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, 5);

        int heard = 0;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged&) { heard++; });
        REQUIRE(Scenes::Switch(Str::Cave, { .NewPlaythrough = true }));
        Scenes::ApplySwitch();
        CHECK(Read(Str::Gold) == Variables::Value(0));
        CHECK(heard == 0);

        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, 5);
        REQUIRE(Scenes::Switch(Str::Cave));
        Storage::Reset(Lifetime::Playthrough);
        CHECK(heard == 2);
        Scenes::Shutdown();
    }

    TEST_CASE("A copy of the values sends nothing") {
        Project project("    Gold: { Default: 0 }\n");
        int heard = 0;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged&) { heard++; });
        Variables copy = Storage::Get(Lifetime::Playthrough).GetValues();
        copy.Set(Str::Gold, 2);
        CHECK(heard == 0);
    }

    TEST_CASE("One that is loaded away from its home is one warning, and removing it there is none") {
        Project project("    Gold: { Default: 0, Home: { Lifetime: Profile } }\n    Broken: {}\n");
        ErrorLog errors;
        WarningLog log;
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        for (int i = 0; i < 2; i++)
            REQUIRE(storage.Load(YAML::Load("Values: { Gold: 5, Broken: 3 }")));

        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("The value Gold is in EveryScene Playthrough, but it is listed in EveryScene Profile") != std::string::npos);

        REQUIRE(AssetManager::Open(project.Folder.Path(), "raw"));
        storage.GetValues().Remove(Str::Gold);
        storage.GetValues().Set("Broken", "word");
        CHECK(log.Warnings.size() == 1);
        for (const std::string& error : errors.Errors)
            CHECK(error.find("needs a Default") != std::string::npos);
    }

    TEST_CASE("A value that is set away from its home is one warning, and no change") {
        Project project("    BestLap: { Default: 0.0, Home: { Lifetime: Profile } }\n");
        int heard = 0;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged&) { heard++; });
        WarningLog log;
        for (float lap : { 70.0f, 60.0f })
            Storage::GetForScene(Str::Cave, Lifetime::Run).GetValues().Set("BestLap", lap);

        CHECK(heard == 0);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("The value BestLap is in ThisScene Run, but it is listed in EveryScene Profile") != std::string::npos);
    }

    TEST_CASE("An old name is one warning with the new one, and has a value of its own") {
        Project project("    Coins: { Default: 3 }\n  Renamed: { Gold: Coins }\n");
        WarningLog log;
        for (int gold : { 5, 6 })
            Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, gold);

        CHECK(Read("Coins") == Variables::Value(3));
        CHECK(Read(Str::Gold) == Variables::Value(6));
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("The value Gold is called Coins now. Use the new name") != std::string::npos);
    }

    TEST_CASE("In an older save, a value with an old name has the new one, in the storage of each scene too") {
        Project project("    Coins: { Default: 3 }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n  Renamed: { Gold: Coins, Handle: Lever }\n");
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        Storage& cave = Storage::GetForScene(Str::Cave, Lifetime::Playthrough);
        const WarningLog log;
        std::string heard;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) { heard += change.Name + " "; });

        REQUIRE(storage.Load(YAML::Load("Values: { Gold: 7, Silver: 2 }")));
        CHECK(Read("Coins") == Variables::Value(7));
        CHECK(storage.GetValues().Get("Silver", 0) == 2);
        CHECK_FALSE(storage.GetValues().Has(Str::Gold));
        CHECK_FALSE(storage.Save()["Values"][Str::Gold]);
        REQUIRE(cave.Load(YAML::Load("Values: { Handle: true }")));
        CHECK(Read("Lever", Str::Cave) == Variables::Value(true));
        CHECK(heard == "Coins Lever ");

        REQUIRE(storage.Load(YAML::Load("Values: { Gold: 7, Coins: 9 }")));
        CHECK(Read("Coins") == Variables::Value(9));
        CHECK_FALSE(storage.GetValues().Has(Str::Gold));
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("Of two old names in one save, the one that was given last counts") {
        Project project("    Coins: { Default: 3 }\n  Renamed: { Gold: Money, Money: Coins }\n");
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        REQUIRE(storage.Load(YAML::Load("Values: { Gold: 7, Money: 8 }")));
        CHECK(Read("Coins") == Variables::Value(8));
        REQUIRE(storage.Load(YAML::Load("Values: { Gold: 7 }")));
        CHECK(Read("Coins") == Variables::Value(7));
    }

    TEST_CASE("Another kind than the listed one is one error when it is set, also in another project") {
        for (int i = 0; i < 2; i++) {
            Project project("    Gold: { Default: 0 }\n");
            ErrorLog log;
            Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, "many");
            Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Gold, 1.5f);
            CheckOnly(log, "The value Gold is a text, but it is listed as a whole number");
        }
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
            CHECK(KnownVariables::GetDefaults().at(Str::Gold).has_value() == hasDefault);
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
