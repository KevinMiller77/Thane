#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include <Dialogue/Dialogue.h>
#include <Dialogue/DialogueStep.h>
#include <Dialogue/RunningTalk.h>
#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "talk_box.h"
#include "temp_folder.h"

using namespace Thane;

namespace Rally {
    static Ref<int> s_Life = CreateRef<int>(0);

    struct Tire {
        int Laps = 20;
        Ref<int> Life = s_Life;

        Unsaved( Life );
    };
}

namespace {
    Str( Garage );

    const std::string s_Tires = "  Row: Rally.Tire\n  Rows:\n";

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::RegisterEngineTypes();
            Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: 1 }\n    Hard: { Laps: 40 }\n");
            Write("Menu", "TextTable", "  Texts:\n    Go: { en: Go }\n");
            Write("Smith", "Dialogue", "  Parts:\n    Start:\n      - { Say: Hello }\n");
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Write(const std::string& name, const std::string& type, const std::string& data) {
            const std::string header = "Thebble: 1\nType: " + type + "\nId: " + Thane::GUID::FromName(type, name).ToString() + "\nTypeVersion: 1\nCodeName: " + name + "\nData:\n";
            REQUIRE(SaveFile(Folder / ("assets/" + name + ".thebble"), header + data));
        }
    };

    size_t CountSteps() {
        const Ref<Dialogue> smith = AssetManager::Load<Dialogue>("Smith");
        return smith->GetParts().empty() ? 0 : smith->GetParts()[0].Steps.GetAll().size();
    }

    class LifeCounter : public NativeScript {
    public:
        inline static long s_Lives = 0;

    protected:
        void OnCreate() override { s_Lives = Rally::s_Life.use_count(); }
    };

    void CheckOnly(const ErrorLog& log, const std::string& expected) {
        REQUIRE(log.Errors.size() == 1);
        CAPTURE(log.Errors[0]);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }
}

TEST_SUITE("ChangedFiles") {
    TEST_CASE("A changed table, text and dialogue are read again, and one that isn't changed stays") {
        Project project;
        ErrorLog log;
        const RowRef<Rally::Tire> link = "Soft";
        const Text go = TextID("Go");
        CHECK(link->Laps == 1);
        CHECK(go.Get() == "Go");
        CHECK(CountSteps() == 1);

        const Rally::Tire* before = &*link;
        AssetManager::ReadChangedFiles();
        CHECK(&*link == before);

        project.Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: 25 }\n    Hard: { Laps: 40 }\n");
        project.Write("Menu", "TextTable", "  Texts:\n    Go: { en: Go on }\n");
        project.Write("Smith", "Dialogue", "  Parts:\n    Start:\n      - { Say: Hello }\n      - { Say: Come in. }\n");
        CHECK(link->Laps == 1);

        AssetManager::ReadChangedFiles();
        CHECK(link->Laps == 25);
        CHECK(go.Get() == "Go on");
        CHECK(CountSteps() == 2);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A talk that starts with a dialogue the game holds is the changed one, and one that runs goes on as it was") {
        Project project;
        const Ref<Dialogue> held = AssetManager::Load<Dialogue>("Smith");
        TalkBox box;
        const Talk before = Dialogues::Start(held, {}, {});
        RunTalkFrame();

        project.Write("Smith", "Dialogue", "  Parts:\n    Start:\n      - { Say: Come in. }\n");
        AssetManager::ReadChangedFiles();
        const Talk after = Dialogues::Start(held, {}, {});
        RunTalkFrame();
        CHECK(box.Heard == "start Hello start Come in. ");
        CHECK(before.IsRunning());

        const Ref<Dialogue> fromCode = CreateRef<Dialogue>();
        fromCode->AddPart("Start").Say("Hm.");
        Dialogues::Start(fromCode, {}, {});
        RunTalkFrame();
        CHECK(box.Heard == "start Hello start Come in. start Hm. ");
        Dialogues::Shutdown();
        Storage::Shutdown();
    }

    TEST_CASE("Of a file that is broken now the old one stays, with one error, until it is right again") {
        Project project;
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);
        CHECK(TextID("Go").Get() == "Go");
        CHECK(CountSteps() == 1);

        const std::pair<const char*, const char*> files[] = { { "Tires", "DataTable" }, { "Menu", "TextTable" }, { "Smith", "Dialogue" } };
        for (const auto& [name, type] : files) {
            project.Write(name, type, "  {Broken");
            ErrorLog log;
            AssetManager::ReadChangedFiles();
            AssetManager::ReadChangedFiles();
            REQUIRE(log.Errors.size() == 2);
            CHECK(log.Errors[1].find(name + std::string(".thebble is broken now, so the game goes on with the one from before")) != std::string::npos);
        }

        ErrorLog log;
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);
        CHECK(TextID("Go").Get() == "Go");
        CHECK(CountSteps() == 1);

        project.Write("Menu", "TextTable", "  Texts:\n    Go: { en: Go on }\n");
        project.Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: 25 }\n");
        AssetManager::ReadChangedFiles();
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 25);
        CHECK(TextID("Go").Get() == "Go on");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Another table that is broken stays too, and one that was broken from the start is read once it is right") {
        Project project;
        project.Write("Rain", "DataTable", s_Tires + "    - Rain\n");
        REQUIRE(AssetManager::Open(project.Folder.Path(), "raw"));
        {
            ErrorLog log;
            CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);
            CHECK_FALSE(Tables::Exists<Rally::Tire>("Rain"));
            CHECK(log.Errors.size() == 1);
        }

        ErrorLog log;
        project.Write("Rain", "DataTable", s_Tires + "    Rain: { Laps: 7 }\n");
        AssetManager::ReadChangedFiles();
        CHECK(Tables::Get<Rally::Tire>("Rain").Laps == 7);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A row that went is one error, and a link to it has the defaults") {
        Project project;
        const RowRef<Rally::Tire> link = "Soft";
        CHECK(link->Laps == 1);

        project.Write("Tires", "DataTable", s_Tires + "    Hard: { Laps: 40 }\n");
        AssetManager::ReadChangedFiles();
        ErrorLog log;
        for (int i = 0; i < 2; i++)
            CHECK(link->Laps == 20);
        CheckOnly(log, "No Rally.Tire has the ID \"Soft\"");
    }

    TEST_CASE("A row from before can be read until the scene ends") {
        Project project;
        Scenes::Use({ { Str::Garage, [](Scene& scene) { scene.CreateEntity().AddComponent<NativeScriptComponent>().Bind<LifeCounter>(); } } }, Scenes::GetID(Str::Garage));
        Scenes::Start();
        const long lives = Rally::s_Life.use_count();

        const Rally::Tire& soft = Tables::Get<Rally::Tire>("Soft");
        const long livesOfTable = Rally::s_Life.use_count() - lives;
        for (int laps : { 25, 260 }) {
            project.Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: " + std::to_string(laps) + " }\n    Hard: {}\n");
            AssetManager::ReadChangedFiles();
            CHECK(Tables::Get<Rally::Tire>("Soft").Laps == laps);
            CHECK(soft.Laps == 1);
        }
        CHECK(Rally::s_Life.use_count() - lives == 3 * livesOfTable);

        REQUIRE(Scenes::Switch(Str::Garage));
        Scenes::ApplySwitch();
        CHECK(LifeCounter::s_Lives - lives == 3 * livesOfTable);
        CHECK(Rally::s_Life.use_count() - lives == livesOfTable);
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 260);
        Scenes::Shutdown();
    }

    TEST_CASE("A table that code saves again is read again too, and can be saved a third time") {
        Project project;
        ErrorLog log;
        for (int laps : { 5, 60, 700 }) {
            const Ref<DataTable> table = CreateRef<DataTable>();
            table->Set("Wet", Rally::Tire { .Laps = laps });
            REQUIRE(AssetManager::Save(table, "Wet.thebble"));
            AssetManager::ReadChangedFiles();
            CHECK(Tables::Get<Rally::Tire>("Wet").Laps == laps);
        }
        CHECK(log.Errors.empty());
    }

    TEST_CASE("The game's own table stays the one that is loaded, so it can be saved again while something links to it") {
        Project project;
        ErrorLog log;
        const Ref<DataTable> own = CreateRef<DataTable>();
        for (int laps : { 5, 60 }) {
            own->Set("Wet", Rally::Tire { .Laps = laps });
            for (int save = 0; save < 2; save++)
                REQUIRE(AssetManager::Save(own, "Wet.thebble"));
            AssetManager::ReadChangedFiles();
            CHECK(AssetManager::Load<DataTable>("Wet") == own);
            CHECK(Tables::Get<Rally::Tire>("Wet").Laps == laps);
        }
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A file that can't be opened yet is tried again, although it is the same") {
        Project project;
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);
        project.Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: 25 }\n");

        const std::filesystem::path file = project.Folder / "assets/Tires.thebble";
        std::filesystem::permissions(file, std::filesystem::perms::none);
        const bool isLocked = !std::ifstream(file).is_open();
        AssetManager::ReadChangedFiles();
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == (isLocked ? 1 : 25));

        std::filesystem::permissions(file, std::filesystem::perms::owner_all);
        AssetManager::ReadChangedFiles();
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 25);
    }

    TEST_CASE("Release doesn't look") {
        Project project;
        AssetManager::KeepShippedFiles();
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);

        project.Write("Tires", "DataTable", s_Tires + "    Soft: { Laps: 25 }\n");
        AssetManager::ReadChangedFiles();
        CHECK(Tables::Get<Rally::Tire>("Soft").Laps == 1);
    }
}
