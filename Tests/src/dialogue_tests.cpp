#include <doctest/doctest.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueStep.h>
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

    std::string Write(const Dialogue& dialogue) {
        YAML::Node data;
        dialogue.Serialize(data);
        return YAML::Dump(data);
    }

    // A project with a list of variables. Without questions at its end
    struct FactsFolder {
        TempFolder Folder;

        void Open(const std::string& rows) {
            AssetTypes::RegisterEngineTypes();
            REQUIRE(SaveFile(Folder / "assets/Facts.thebble", "Thebble: 1\nType: DataTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n  Row: KnownVariable\n  Rows:\n" + rows));
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        void Close() {
            Dialogues::Shutdown();
            AssetManager::Open(Folder / "missing", "raw");
        }

        ~FactsFolder() { Close(); }
    };

    void CheckVariables(const std::string& step, const std::string& problem) {
        CAPTURE(step);
        const LoadedDialogue file("  Parts:\n    Start:\n      - { Say: Hi, " + step + " }\n");
        REQUIRE(file.Loaded);
        CHECK(file.Loaded->GetParts()[0].Steps.GetAll().size() == 1);
        CHECK(AssetFile::Save(*file.Loaded, file.Folder / "Copy.thebble"));
        if (problem.empty())
            CHECK(file.Log.Errors.empty());
        else
            CheckOnly(file.Log, "line 9: " + problem);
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
            REQUIRE(parts[0].Steps.GetAll().size() == 2);
            CHECK(parts[0].Steps.GetAll()[0].Notes == Notes { { "Mood", "Angry" } });
            CHECK(parts[0].Steps.GetAll()[1].Say == Text("Come in."));
            CHECK(parts[1].Name == "Shop");
            CHECK(parts[1].Steps.GetAll().empty());
        }
        CHECK(file.Log.Errors.empty());
    }

    TEST_CASE("AssetManager writes the file again if variables are set in another order, and leaves it alone if only the words of a step are") {
        TempFolder folder;
        const std::filesystem::path path = folder / "assets/Smith.thebble";
        const auto makeText = [](const std::string& step) { return s_Header + "  Parts:\n    Start:\n      - " + step + "\n    Add: [{ Say: Ho }]\n"; };
        const std::string byHand = makeText("{ Say: Hi, By: Smith, Set: { Gold: 1, Job: Done, Set: [1, 2] } }");
        const ErrorLog log;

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

        CHECK(saveOver("{ By: Smith, Say: Hi, Set: { Gold: 1, Job: Done, Set: [1, 2] } }") == byHand);
        const std::string saved = saveOver("{ By: Smith, Say: Hi, Set: { Job: Done, Gold: 1, Set: [1, 2] } }");
        CHECK(saved.find("Job:") < saved.find("Gold:"));
        for (const std::string& error : log.Errors)
            CHECK(error.find("isn't a known variable") != std::string::npos);

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A mistake is an error with the file and the line, and it can't be saved then") {
        const LoadedDialogue file("  Parts:\n    Start:\n      - { Say: Hello }\n      - { Saay: Come in. }\n");
        CheckOnly(file.Log, "Smith.thebble, line 10: a step is left out, because Saay isn't known in it. Did you mean Say?");
        REQUIRE(file.Loaded);
        CHECK(file.Loaded->GetParts()[0].Steps.GetAll().size() == 1);
        CHECK_FALSE(AssetFile::Save(*file.Loaded, file.Folder / "Copy.thebble"));
    }

    TEST_CASE("A mistake around the steps is an error, and the rest is kept") {
        const LoadedDialogue noList("  Parts:\n    Start: []\n    Shop: { Say: Hi }\n");
        CheckOnly(noList.Log, "line 9: Shop needs a list of steps, each with a - in front of it");
        CHECK(noList.Loaded->GetParts().size() == 1);

        const LoadedDialogue twice("  Parts:\n    Start: [{ Say: First }]\n    Start: [{ Say: Second }]\n");
        CheckOnly(twice.Log, "line 9: Start is there twice. The first one is used, in line 8");
        REQUIRE(twice.Loaded->GetParts().size() == 1);
        CHECK(twice.Loaded->GetParts()[0].Steps.GetAll()[0].Say == Text("First"));

        const LoadedDialogue emptyFirst("  Parts:\n    Start:\n    Start: [{ Say: Second }]\n");
        CheckOnly(emptyFirst.Log, "line 8: Start needs a list of steps");
        REQUIRE(emptyFirst.Loaded->GetParts().size() == 1);
        CHECK(emptyFirst.Loaded->GetParts()[0].Steps.GetAll()[0].Say == Text("Second"));

        CheckOnly(LoadedDialogue("  Parts:\n    Start: &start\n      - Answers:\n          - Say: Again\n            Then: *start\n").Log, "line 9: a step is left out, because it stands in itself");
        CheckOnly(LoadedDialogue("  Note: { Box: Radio }\n  Parts: { Start: [] }\n").Log, "line 7: Note isn't known in a Dialogue. Did you mean Notes?");
        CheckOnly(LoadedDialogue("  Notes: Radio\n  Parts: { Start: [] }\n").Log, "line 7: Notes are a map of words");
        CheckOnly(LoadedDialogue("  Parts: { Start: [], ~: [] }\n").Log, "line 7: an ID is a word");
    }

    TEST_CASE("A part that isn't there is an error, and the file can still be saved") {
        const LoadedDialogue file("  Parts:\n    Start:\n      - { Say: Hi, JumpTo: Shpo }\n    Shop: []\n");
        CheckOnly(file.Log, "line 9: there is no part Shpo, so the talk ends there. Did you mean Shop?");
        CHECK(file.Loaded->GetParts()[0].Steps.GetAll()[0].JumpTo->Part == "Shpo");
        CHECK(AssetFile::Save(*file.Loaded, file.Folder / "Copy.thebble"));

        CheckOnly(LoadedDialogue("  Parts: { Shop: [] }\n").Log, "line 7: there is no part Start, and a dialogue begins with it");
        CheckOnly(LoadedDialogue("").Log, "there is no part Start");
        CheckOnly(LoadedDialogue("  Prats: { Start: [] }\n").Log, "Prats isn't known in a Dialogue. Did you mean Parts?");
    }

    TEST_CASE("Parts of another dialogue are checked too, also if both visit each other") {
        TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        const std::string chatID = "7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23", missingID = "11111111-3b54-4a86-9e0d-5c1b8a7f6e23";
        const std::string visit = "  Parts:\n    Start:\n      - Visit: { Dialogue: ";
        REQUIRE(SaveFile(folder / "assets/Smith.thebble", s_Header + visit + chatID + ", Part: Bye }\n      - Visit: { Dialogue: " + chatID + ", Part: By }\n      - JumpTo: { Dialogue: " + missingID + ", Part: Bye }\n"));
        REQUIRE(SaveFile(folder / "assets/Chat.thebble", "Thebble: 1\nType: Dialogue\nId: " + chatID + "\nTypeVersion: 1\nCodeName: Chat\nData:\n" + visit + "2b81d0c4-3b54-4a86-9e0d-5c1b8a7f6e23, Part: Start }\n    Bye: []\n"));
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));

        const ErrorLog log;
        CHECK(AssetManager::Load<Dialogue>("Smith")->GetParts().size() == 1);
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("line 10: there is no part By in the dialogue Chat.thebble, so the talk ends there. Did you mean Bye?") != std::string::npos);
        CHECK(log.Errors[1].find("line 11: there is no dialogue with the ID " + missingID) != std::string::npos);

        CHECK(AssetManager::Load<Dialogue>("Chat")->GetParts().size() == 2);
        CHECK(log.Errors.size() == 2);
        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("A broken dialogue has its own errors, and what goes there gets none. Another type of asset is no dialogue") {
        const std::string otherID = "7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23";
        const auto findErrors = [&](const std::string& type, const std::string& data) {
            TempFolder folder;
            AssetTypes::RegisterEngineTypes();
            REQUIRE(SaveFile(folder / "assets/Smith.thebble", s_Header + "  Parts:\n    Start:\n      - JumpTo: { Dialogue: " + otherID + ", Part: Bye }\n"));
            REQUIRE(SaveFile(folder / "assets/Other.thebble", "Thebble: 1\nType: " + type + "\nId: " + otherID + "\nTypeVersion: 1\nCodeName: Other\nData:\n" + data));
            REQUIRE(AssetManager::Open(folder.Path(), "raw"));

            const ErrorLog log;
            REQUIRE(AssetManager::Load<Dialogue>("Smith"));
            const std::vector<std::string> errors = log.Errors;
            AssetManager::Open(folder / "missing", "raw");
            return errors;
        };

        CHECK(findErrors("Dialogue", "  Parts: { Bye: [] }\n").empty());
        CHECK(findErrors("Dialogue", "  Parts: [Bye]\n").empty());
        CHECK(findErrors("Dialogue", "  [Bye]\n").empty());

        const std::vector<std::string> errors = findErrors("TextTable", "  Parts: { Bye: [] }\n");
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].find("there is no dialogue with the ID " + otherID) != std::string::npos);
    }

    TEST_CASE("Who speaks has to be a row, if there is a table of the speakers") {
        TempFolder folder;
        AssetTypes::RegisterEngineTypes();
        const std::string castID = "7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23", missingID = "11111111-3b54-4a86-9e0d-5c1b8a7f6e23", textsID = "22222222-3b54-4a86-9e0d-5c1b8a7f6e23";
        const std::string lines = "\n  RemembersLines: true\n  Parts:\n    Start:\n      - { By: Smith, Say: Hi }\n      - Say: Hi\n        By: Smth\n      - { Say: Nobody. }\n";
        const auto saveCast = [&](const std::string& rows) {
            REQUIRE(SaveFile(folder / "assets/Cast.thebble", "Thebble: 1\nType: DataTable\nId: " + castID + "\nTypeVersion: 1\nCodeName: Cast\nData:\n  Row: Speaker\n  Rows: " + rows + "\n"));
            REQUIRE(AssetManager::Open(folder.Path(), "raw"));
        };
        REQUIRE(SaveFile(folder / "assets/Texts.thebble", "Thebble: 1\nType: TextTable\nId: " + textsID + "\nTypeVersion: 1\nData:\n  Texts: {}\n"));
        REQUIRE(SaveFile(folder / "assets/Smith.thebble", s_Header + "  Speakers: " + castID + lines));
        saveCast("{ Smith: {}, Engineer: {} }");

        const ErrorLog log;
        const Ref<Dialogue> dialogue = AssetManager::Load<Dialogue>("Smith");
        CheckOnly(log, "line 13: Smth isn't a row in the table of the speakers. Did you mean Smith?");
        CHECK(dialogue->GetParts()[0].Steps.GetAll().size() == 3);
        CHECK(dialogue->RemembersLines());

        REQUIRE(AssetFile::Save(*dialogue, folder / "assets/Smith.thebble"));
        CHECK(AssetFile::Load<Dialogue>(folder / "assets/Smith.thebble")->GetSpeakers().GetID().ToString() == castID);
        CHECK(log.Errors.size() == 2);

        dialogue->AddPart("More").Say("Engineer", "Box, box.").Say("Enginer", "Box, box.");
        CHECK(dialogue->CopyPartsForTalk().back().Steps.GetAll().size() == 2);
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[2].find("the part More, step 2 (Say, By): Enginer isn't a row in the table of the speakers. Did you mean Engineer?") != std::string::npos);

        const Ref<Dialogue> made = CreateRef<Dialogue>();
        made->SetCodeName("Made");
        made->SetSpeakers(AssetManager::Load<DataTable>("Cast"));
        made->AddPart("Start").Say("Enginer", "Box, box.");
        made->CopyPartsForTalk();
        REQUIRE(log.Errors.size() == 4);
        CHECK(log.Errors[3].find("Made, made in code: the part Start, step 1 (Say, By): Enginer isn't a row") != std::string::npos);
        REQUIRE(AssetManager::Save(made, "Made.thebble"));
        CHECK(AssetFile::Load<Dialogue>(folder / "assets/Made.thebble")->GetSpeakers().GetID().ToString() == castID);

        for (const std::string& id : { missingID, textsID }) {
            const LoadedDialogue noTable("  Speakers: " + id + lines);
            CheckOnly(noTable.Log, id == textsID ? "Texts.thebble" : missingID);
            CHECK(noTable.Loaded->GetSpeakers().GetID().ToString() == id);
        }

        saveCast("{ Smith: {}, Engineer: {} }\n  Renamed: { Smth: Smith }");
        CHECK(LoadedDialogue("  Speakers: " + castID + lines).Log.Errors.empty());

        saveCast("{ Smith: , Engineer: {} }");
        CheckOnly(LoadedDialogue("  Speakers: " + castID + lines).Log, "Smith needs its fields");
        AssetManager::Open(folder / "missing", "raw");

        CheckOnly(LoadedDialogue("  Speakers: Cast" + lines).Log, "line 7: Speakers needs the ID of a data table");
        CheckOnly(LoadedDialogue("  Speakers:" + lines).Log, "line 7: Speakers needs the ID of a data table");
        CheckOnly(LoadedDialogue("  RemembersLines: maybe\n  Parts: { Start: [] }\n").Log, "line 7: RemembersLines is true or false");
    }

    TEST_CASE("Variables have to be listed, and a question can only be asked") {
        FactsFolder facts;
        facts.Open("    Gold: { Default: 0 }\n    BestLap: { Default: 0.0 }\n    Job: { Default: Open }\n    Broken: {}\n    Listed: { Default: 1 }\n");

        {
            const ErrorLog log;
            Dialogues::AddQuestion("LapsLeft", [](const Talk&) { return 3; });
            Dialogues::AddQuestion("Listed", [](const Talk&) { return true; });
            CHECK(log.Errors.empty());
        }
        for (const auto& [name, problem] : { std::pair("LapsLeft", "two questions with the name LapsLeft. The first one is used"), std::pair("", "needs a name and a function") }) {
            const ErrorLog log;
            Dialogues::AddQuestion(name, [](const Talk&) { return true; });
            CheckOnly(log, problem);
        }
        {
            const LoadedDialogue first("  Parts: { Start: [{ Say: Hi, Set: { Listed: 2 } }] }\n");
            REQUIRE(first.Log.Errors.size() == 2);
            CHECK(first.Log.Errors[0].find("Broken") != std::string::npos);
            CHECK(first.Log.Errors[1].find("Listed is a variable, so it can't be a question too. Files use the variable") != std::string::npos);
        }

        const std::string known = "If: { Gold: \">= 20\", LapsLeft: 3, Broken: 1, Listed: 1 }, Set: { Gold: 5.0, BestLap: 5, Job: Done, Broken: 1, Listed: 2 }, Add: { Gold: -20, BestLap: 0.5 }";
        CheckVariables(known, "");
        CheckVariables("If: { Gld: 20 }", "Gld isn't a known variable. Did you mean Gold?");
        CheckVariables("If: { Gold: many }", "Gold is a whole number, and can't be compared with a text");
        CheckVariables("If: { Listed: true }", "Listed is a whole number, and can't be compared with true or false");
        CheckVariables("Set: { Lapsleft: 20 }", "Lapsleft isn't a known variable. Did you mean LapsLeft?");
        CheckVariables("Set: { LapsLeft: 20 }", "LapsLeft is a question to the game, so it can't be changed");
        CheckVariables("Add: { LapsLeft: 1 }", "LapsLeft is a question");
        CheckVariables("Set: { Gold: many }", "Gold is a whole number, and can't be set to a text");
        CheckVariables("Add: { Gold: 0.5 }", "Gold is a whole number, and can't be added to with a number");
        CheckVariables("Add: { Job: 1 }", "Job is a text, and can't be added to with a whole number");

        CheckOnly(LoadedDialogue("  Parts:\n    Start:\n      - Say: Hi\n        Set:\n          Gold: 5\n          Glod: 6\n").Log, "line 12: Glod isn't a known variable");
        CheckOnly(LoadedDialogue("  Parts:\n    Start:\n      - Answers:\n          - { Say: Hi, If: { Gld: 3 } }\n").Log, "line 10: Gld isn't a known variable");
        CheckOnly(LoadedDialogue("  Parts:\n    Start:\n      - Answers:\n          - { Say: Hi, Add: { Gld: 3 } }\n").Log, "line 10: Gld isn't a known variable");
    }

    TEST_CASE("Without a list the error says where names come from, and with a broken one nothing false is told") {
        FactsFolder facts;
        facts.Open("    Gold: { Default: 0 }\n    Job:\n");
        const LoadedDialogue file("  Parts: { Start: [{ Say: Hi, If: { Job: Open, Nobody: 3 } }] }\n");
        CheckOnly(file.Log, "Job needs its fields");

        const TempFolder noList;
        REQUIRE(AssetManager::Open(noList.Path(), "raw"));
        CheckVariables("If: { Gold: 20 }", "Gold isn't a known variable. Files can only use what a data table with Row: KnownVariable lists, and what Dialogues::AddQuestion adds");
    }

    TEST_CASE("Without a project only what the file itself says is checked") {
        const std::string unknown = "      - { By: Nobody, Say: Hi, If: { Gold: 20 }, Set: { Gold: 3 } }\n      - JumpTo: { Dialogue: 11111111-3b54-4a86-9e0d-5c1b8a7f6e23, Part: Bye }\n";
        const std::string start = "  Speakers: 22222222-3b54-4a86-9e0d-5c1b8a7f6e23\n  Parts:\n    Start:\n" + unknown;
        const LoadedDialogue alone(start);
        CHECK(alone.Log.Errors.empty());
        CHECK(alone.Loaded->GetSpeakers().GetID().ToString() == "22222222-3b54-4a86-9e0d-5c1b8a7f6e23");
        CheckOnly(LoadedDialogue(start + "      - JumpTo: Shpo\n    Shop: []\n").Log, "line 12: there is no part Shpo, so the talk ends there. Did you mean Shop?");
        CheckOnly(LoadedDialogue(start + "      - { Say: A, Once: Run, Name: Hi }\n      - { Say: B, Once: Run, Name: Hi }\n").Log, "line 13: Hi is already the Name of another one");
    }

    TEST_CASE("The question of a script ends with it, and then its name is free") {
        struct Asks : NativeScript {
            void OnCreate() override { Dialogues::AddQuestion("LapsLeft", [this](const Talk&) { return 3; }); }
        };

        const Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->OnPlay();
        const auto addAsking = [&] {
            Entity entity = scene->CreateEntity();
            entity.AddComponent<NativeScriptComponent>().Bind<Asks>();
            scene->OnFixedUpdateRuntime(0.1f);
            return entity;
        };

        const ErrorLog log;
        const Entity first = addAsking();
        CHECK(Dialogues::IsQuestion("LapsLeft"));
        scene->RemoveEntity(first);
        CHECK_FALSE(Dialogues::IsQuestion("LapsLeft"));
        CHECK_FALSE(Dialogues::GetKnownNames()->contains("LapsLeft"));

        addAsking();
        CHECK(Dialogues::IsQuestion("LapsLeft"));
        CHECK(log.Errors.empty());

        scene->OnStop();
        Dialogues::Shutdown();
    }

    TEST_CASE("The question of a state ends with it, and another one can add it again") {
        class Race : public AppState {
        public:
            void Ask() {
                AddQuestion("LapsLeft", [this](const Talk&) { return 3; });
            }

            void OnAttach() override { Ask(); }
        };

        const ErrorLog log;
        for (int i = 0; i < 2; i++) {
            const Ref<Race> race = CreateRef<Race>();
            AppStates::Push(race);
            AppStates::ApplyChanges();
            CHECK(Dialogues::IsQuestion("LapsLeft"));

            race->Close();
            AppStates::ApplyChanges();
            CHECK_FALSE(Dialogues::IsQuestion("LapsLeft"));
            CHECK(log.Errors.empty());
        }

        CreateRef<Race>()->Ask();
        CheckOnly(log, "calls AddQuestion before it is on");
        CHECK_FALSE(Dialogues::IsQuestion("LapsLeft"));

        AppStates::Shutdown();
        Dialogues::Shutdown();
    }

    TEST_CASE("Made in code it is the same as from a file, and comes back from its own file, with every word") {
        FactsFolder facts;
        facts.Open("    PitStop: { Default: false }\n    Gold: { Default: 0 }\n    Laps: { Default: 0 }\n    Rain: { Default: false }\n    Job: { Default: Open }\n");

        const Ref<Dialogue> made = CreateRef<Dialogue>();
        REQUIRE(AssetManager::Save(made, "Made.thebble"));
        const Thane::GUID madeID = made->GetID();
        made->SetNotes({ { "Box", "Radio" } });
        made->SetRemembersLines(true);

        DialogueSteps& start = made->AddPart("Start");
        made->AddPart("Shop").Send("OpenShop", { { "Page", 2 } }).Step().SendAndWait("WalkOver").Step().End();
        start.Say("Engineer", "Box, box.").Once(Once::Run).Seconds(2.5f)
            .Answers({ Answer("I come in.").Set("PitStop", true).Set("Job", "Done").Then(DialogueSteps().Say("Good.")), Answer("I stay out.").If("Laps", Compare::Less, 3).If("Rain", false).If("Laps", Compare::Greater, 0).OrIf("Job", "Done").If("Gold", Compare::NotEqual, 0).Reason("No tires left."),
                       Answer("Pay.").Name("Pay").Once(Once::ThisTalk).Notes({ { "Icon", "Coin" } }).Add("Gold", -5).Add("Gold", -5).Send("Paid", { { "Sum", 10 } }).JumpTo("Shop", madeID), Answer("Wait.").SendAndWait("Sit").Visit("Shop") })
            .Then(DialogueSteps().Say("Rich!")).Else(DialogueSteps().Say("Poor.")).If("Job", "Done")
            .OneOf({ DialogueSteps().Say("A"), DialogueSteps().Say("B").Step().JumpTo("Shop") }, PickOrder::Next).Name("Hints")
            .OneOf({ DialogueSteps().Say("C"), DialogueSteps() });
        made->AddPart("Start").Step().Add("Gold", -20).Notes({ { "Mood", "Angry" } }).Step().Set("Job", "Open").Step().JumpTo("Shop").If("Gold", 3).Step().Visit("Shop");

        const LoadedDialogue file(R"(  RemembersLines: true
  Notes: { Box: Radio }
  Parts:
    Start:
      - { By: Engineer, Say: "Box, box.", Once: Run, Seconds: 2.5 }
      - Answers:
          - { Say: I come in., Set: { PitStop: true, Job: Done }, Then: [{ Say: Good. }] }
          - { Say: I stay out., If: [{ Laps: ["< 3", "> 0"], Rain: false }, { Job: Done, Gold: "!= 0" }], Reason: No tires left. }
          - { Name: Pay, Once: ThisTalk, Say: Pay., Add: { Gold: -10 }, Send: Paid, Values: { Sum: 10 }, JumpTo: { Dialogue: )" + madeID.ToString() + R"(, Part: Shop }, Notes: { Icon: Coin } }
          - { Say: Wait., Send: Sit, Waits: true, Visit: Shop }
      - { If: { Job: Done }, Then: [{ Say: Rich! }], Else: [{ Say: Poor. }] }
      - { Name: Hints, Pick: Next, OneOf: [{ Say: A }, [{ Say: B }, { JumpTo: Shop }]] }
      - { OneOf: [{ Say: C }, []] }
      - { Add: { Gold: -20 }, Notes: { Mood: Angry } }
      - { Set: { Job: Open } }
      - { If: { Gold: 3 }, JumpTo: Shop }
      - { Visit: Shop }
    Shop:
      - { Send: OpenShop, Values: { Page: 2 } }
      - { Send: WalkOver, Waits: true }
      - { End: true }
)");
        REQUIRE(file.Loaded);
        CHECK(Write(*made) == Write(*file.Loaded));

        CHECK(file.Log.Errors.empty());

        REQUIRE(AssetManager::Save(made, "Made.thebble"));
        const ErrorLog log;
        const Ref<Dialogue> loaded = AssetFile::Load<Dialogue>(facts.Folder / "assets/Made.thebble");
        REQUIRE(loaded);
        CHECK(Write(*loaded) == Write(*made));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("What code has put together wrong can't be saved, and the error says where and what") {
        const Text hi = "Hi";
        const DialogueSteps inside = DialogueSteps().Say("Hi");
        const std::pair<DialogueSteps, std::string> wrong[] = {
            { DialogueSteps().Say(hi).If("Gold", 20).Then(inside), "the part Start, step 2 (Then): a step is left out, because Then needs If" },
            { DialogueSteps().Once(Once::Run).Say(hi), "the part Start, step 1 (Once): a step is left out, because it does nothing. Words such as If and Once come after the step they belong to" },
            { DialogueSteps().Say(hi).Else(inside), "step 1 (Say, Else): a step is left out, because Else needs If" },
            { DialogueSteps().Say(hi).If("Gold", 3).Else(inside), "step 1 (Say, If, Else): a step is left out, because Say can't stand in one step with Else" },
            { DialogueSteps().Then(inside).Else(inside), "Else needs If" },
            { DialogueSteps().Set("Gold", 1).Seconds(5.0f), "Seconds needs Say or Answers" },
            { DialogueSteps().Say(hi).Seconds(0.0f), "Seconds needs a number above 0" },
            { DialogueSteps().OneOf({ inside, inside }, PickOrder::Next), "OneOf needs a Name beside it" },
            { DialogueSteps().OneOf({}), "OneOf needs a list" },
            { DialogueSteps().Set("Gold", 1).Once(Once::Run), "Once needs a Name beside it" },
            { DialogueSteps().Say("").Once(Once::Run), "Once needs a Name beside it" },
            { DialogueSteps().Answers({}), "Answers needs a list" },
            { DialogueSteps().Answers({ Answer("A"), Answer("B").Reason("No") }), "the part Start, step 1 (Answers), answer 2 (Say, Reason): an answer is left out, because Reason needs If" },
            { DialogueSteps().Answers({ Answer("A").JumpTo("Start").Visit("Start") }), "nothing comes back from JumpTo" },
            { DialogueSteps().Answers({ Answer("A").Send("One").Send("Two") }), "Send is in it twice" },
            { DialogueSteps().Answers({ Answer("A").Set("Gold", 1).Set("Gold", 2) }), "Gold is in it twice" },
            { DialogueSteps().Answers({ Answer("A").Add("Gold", 1).Add("Gold", "two") }), "Gold can only be added to with a number" },
            { DialogueSteps().Say(hi).Once(Once::Run).Once(Once::Profile), "Once is in it twice" },
            { DialogueSteps().Say(hi).Send("One").Send("Two"), "Send is in it twice. In code a new step begins with Step()" },
            { DialogueSteps().Say(hi).Step(), "step 2: a step is left out, because it does nothing" },
            { DialogueSteps().Say(hi).If("", 3), "the name of a variable is a word" },
            { DialogueSteps().Say(hi).Name(""), "Name needs a word" },
            { DialogueSteps().Set("", 1), "Set needs a word" },
            { DialogueSteps().Add("", 1), "Add needs a word" },
            { DialogueSteps().Send(""), "Send needs a word" },
            { DialogueSteps().Send("Shop", { { "", 1 } }), "Values needs a word" },
            { DialogueSteps().JumpTo(""), "JumpTo needs a word" },
            { DialogueSteps().Then(DialogueSteps().Say(hi).Seconds(-1.0f)).If("Gold", 3), "the part Start, step 1 (Then, If), Then, step 1 (Say, Seconds): a step is left out" },
            { DialogueSteps().OneOf({ inside, DialogueSteps().Else(inside) }), "step 1 (OneOf), list 2, step 1 (Else): a step is left out" }
        };

        for (const auto& [steps, problem] : wrong) {
            CAPTURE(problem);
            TempFolder folder;
            const Ref<Dialogue> made = CreateRef<Dialogue>();
            made->AddPart("Start") = steps;

            const ErrorLog log;
            CHECK_FALSE(AssetFile::Save(*made, folder / "Made.thebble"));
            CheckOnly(log, problem);
        }
    }

    TEST_CASE("Steps can be put into themselves, because each call takes a copy") {
        DialogueSteps steps;
        steps.Say("Hi").Then(steps).If("Gold", 3).Else(steps);
        REQUIRE(steps.GetAll().size() == 2);
        CHECK(steps.GetAll()[1].Then.size() == 1);
        CHECK(steps.GetAll()[1].Else.size() == 2);

        const Answer answer = Answer("One").Then(steps);
        Answer other = answer;
        other.JumpTo("Shop");
        CHECK_FALSE(DialogueSteps().Answers({ answer }).GetAll()[0].Answers[0].JumpTo);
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
