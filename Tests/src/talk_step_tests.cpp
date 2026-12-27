#include <doctest/doctest.h>

#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "talk_box.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Cave );
    Str( Gold );
    Str( Shop );

    // Two variables of the playthrough and one of the scene, and a scene that is on
    struct Game {
        TempFolder Folder;

        Game() {
            AssetTypes::RegisterEngineTypes();
            const std::string rows = "    Gold: { Default: 0 }\n    Job: { Default: Open }\n    Lever: { Default: false, Home: { Reach: ThisScene } }\n";
            REQUIRE(SaveFile(Folder / "assets/Facts.thebble", "Thebble: 1\nType: DataTable\nId: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23\nTypeVersion: 1\nData:\n  Row: KnownVariable\n  Rows:\n" + rows));
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));

            Scenes::Use({ { Str::Cave, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
            Scenes::Start();
            Scenes::ApplySwitch();
        }

        ~Game() {
            Dialogues::Shutdown();
            Scenes::Shutdown();
            Storage::Shutdown();
            AssetManager::Open(Folder / "missing", "raw");
        }

        static Variables& GetValues() { return Storage::Get(Lifetime::Playthrough).GetValues(); }
    };

    Talk StartTalk(const DialogueSteps& start, const DialogueSteps& shop = {}) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Smith");
        dialogue->AddPart("Start") = start;
        dialogue->AddPart(Str::Shop) = shop;
        return Scenes::GetCurrent()->StartDialogue(dialogue);
    }

    std::string RunThrough(const DialogueSteps& start, const DialogueSteps& shop = {}) {
        TalkBox box;
        Talk talk = StartTalk(start, shop);
        while (talk.IsRunning()) {
            RunTalkFrame();
            if (!talk.NextLine())
                break;
        }

        talk.Stop();
        return box.Heard;
    }

    DialogueSteps Say(const char* words) { return DialogueSteps().Say(words); }

    // For effects on a line, which code can't make
    DialogueSteps Read(const char* steps) { return DialogueSteps(ReadSteps(YAML::Load(steps))); }
}

TEST_SUITE("Talk steps") {
    TEST_CASE("If skips a step, or chooses between two lists") {
        Game game;
        const DialogueSteps steps = DialogueSteps().Say("Rich").If(Str::Gold, Compare::GreaterEqual, 20)
            .Then(Say("Open").Say("Still")).Else(Say("Done")).If("Job", "Open")
            .Then(Say("Never")).If("Unknown", true)
            .Then(Say("Never")).Else(Say("Else")).If("Gld", Compare::NotEqual, 3).Say("Last");
        CHECK(RunThrough(steps) == "start Open Still Else Last end ");

        Game::GetValues().Set(Str::Gold, 20);
        Game::GetValues().Set("Job", "Done");
        CHECK(RunThrough(steps) == "start Rich Done Else Last end ");
    }

    TEST_CASE("A variable of this scene is that of the owner's scene") {
        Game game;
        Storage::GetForScene("Lake", Lifetime::Playthrough).GetValues().Set("Lever", true);
        const DialogueSteps steps = Say("Open").If("Lever", true).Say("Hm");
        CHECK(RunThrough(steps) == "start Hm end ");

        Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues().Set("Lever", true);
        CHECK(RunThrough(steps) == "start Open Hm end ");
    }

    TEST_CASE("Effects happen after the line, in their order, and after what is in Then") {
        Game game;
        TalkBox box;
        Talk talk;
        const Listener sent = Events::Listen<DialogueSent>([&](const DialogueSent& message) {
            CHECK(message.Talk == talk);
            if (message.Is("OpenShop"))
                box.Heard += "shop" + std::to_string(message.Values.Get("Page", 0)) + " ";
        });
        const Listener changed = Events::Listen<VariableChanged>([&](const VariableChanged& change) { box.Heard += change.Name + " "; });

        const WarningLog warnings;
        talk = StartTalk(Read(R"(
- { Say: Hi, Add: { Gold: -20 }, Send: OpenShop, Values: { Page: 2 }, Set: { Job: Done, Lever: true } }
- { If: { Job: Done }, Then: [{ Say: Inside }], Add: { Gold: 5 } }
- { Set: { Glod: 1, Gold: many } }
- { If: { Job: Open }, Then: [{ Say: Never }], Else: [{ Say: Bye }], Add: { Gold: 100 } }
- { Say: Last }
)"));
        RunTalkFrame();
        CHECK(box.Heard == "start Hi ");
        CHECK(talk.NextLine());
        CHECK(box.Heard == "start Hi ");
        RunTalkFrame();
        CHECK(box.Heard == "start Hi Job Lever Gold shop2 Inside ");
        CHECK(Game::GetValues().Get(Str::Gold, 0) == -20);

        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Hi Job Lever Gold shop2 Inside Gold Bye ");
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Hi Job Lever Gold shop2 Inside Gold Bye Last ");
        CHECK(Game::GetValues().Get(Str::Gold, 0) == -15);
        CHECK(Storage::GetForScene(Str::Cave, Lifetime::Playthrough).GetValues().Get("Lever", false));
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("Who hears a change in the middle of a step can stop the talk or start another one, but not go on") {
        Game game;
        TalkBox box;
        Talk talk;
        bool stops = false;
        const Listener listener = Events::Listen<VariableChanged>([&](const VariableChanged& change) {
            box.Heard += change.Name + " ";
            CHECK_FALSE(talk.NextLine());
            StartTalk(Say("Other"));
            if (stops)
                talk.Stop();
        });

        const DialogueSteps steps = DialogueSteps().Set(Str::Gold, 1).Set("Job", "Done").Say("Hi");
        talk = StartTalk(steps);
        RunTalkFrame();
        CHECK(box.Heard == "start Gold Job Hi ");
        talk.Stop();
        Storage::Reset(Lifetime::Playthrough);

        Dialogues::Shutdown();
        box.Heard.clear();
        stops = true;
        talk = StartTalk(Read("- { Say: Hi, Set: { Gold: 1, Job: Done }, Send: Never }\n- { Say: Never }"));
        RunTalkFrame();
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Hi Gold stopped ");
        CHECK(Game::GetValues().Get("Job", "Open") == "Open");
        RunTalkFrame();
        CHECK(box.Heard == "start Hi Gold stopped start Other ");
    }

    TEST_CASE("Nobody asks for a message, and that is one warning with the dialogue and the part") {
        Game game;
        const Listener other = Events::Listen<DialogueSent>([](const DialogueSent& sent) { CHECK_FALSE(sent.Is("OpenShop")); });
        const WarningLog log;
        for (int i = 0; i < 2; i++)
            CHECK(RunThrough(DialogueSteps().Send("OpenShp")) == "start end ");

        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Smith sends OpenShp in the part Start, and nobody asks for it with Is(\"OpenShp\")") != std::string::npos);
    }

    TEST_CASE("A question is asked when a step needs it, with the talk, and can stop it") {
        Game game;
        int asked = 0;
        Talk seen;
        Dialogues::AddQuestion("LapsLeft", [&](const Talk& talk) {
            seen = talk;
            return ++asked;
        });
        Dialogues::AddQuestion("StopsIt", [](const Talk& talk) {
            talk.Stop();
            return true;
        });

        TalkBox box;
        Talk talk = StartTalk(Say("Hello").Say("Two").If("LapsLeft", Compare::Less, 2).Say("Three").If("LapsLeft", Compare::Less, 2).Say("Never").If("StopsIt", true).Say("Last"));
        RunTalkFrame();
        CHECK(asked == 0);
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(asked == 1);
        CHECK(seen == talk);
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(asked == 2);
        CHECK(box.Heard == "start Hello Two stopped ");
    }

    TEST_CASE("A question that gives another kind than the file asks for is one error, and false") {
        Game game;
        Dialogues::AddQuestion("CanPay", [](const Talk&) { return 1; });
        const DialogueSteps steps = Say("Never").If("CanPay", true).Say("Last");

        const ErrorLog log;
        for (int i = 0; i < 2; i++)
            CHECK(RunThrough(steps) == "start Last end ");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Smith asks the game, and the answer doesn't fit: CanPay is a whole number, and can't be compared with true or false") != std::string::npos);
    }

    TEST_CASE("Of two questions with one name the first is asked") {
        Game game;
        const ErrorLog log;
        for (int laps : { 3, 4 })
            Dialogues::AddQuestion("LapsLeft", [laps](const Talk&) { return laps; });
        CHECK(log.Errors.size() == 1);
        CHECK(RunThrough(Say("Three").If("LapsLeft", 3).Say("Four").If("LapsLeft", 4)) == "start Three end ");
    }

    TEST_CASE("If a variable has the name of a question, the variable counts") {
        Game game;
        Dialogues::AddQuestion(Str::Gold, [](const Talk&) { return 100; });
        CHECK(RunThrough(Say("Rich").If(Str::Gold, 100).Say("Last")) == "start Last end ");
    }
}
