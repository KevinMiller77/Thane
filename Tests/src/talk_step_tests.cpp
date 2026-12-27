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

    TEST_CASE("A state that is pushed when a value changes is on before the next line") {
        Game game;
        TalkBox box;
        const Listener pushes = Events::Listen<VariableChanged>([](const VariableChanged&) { AppStates::Push(CreateRef<AppState>()); });
        StartTalk(DialogueSteps().Set(Str::Gold, 1).Say("Hi"));

        RunTalkFrame();
        CHECK(box.Heard == "start ");
        CHECK(AppStates::GetFromBottom().size() == 1);
        RunTalkFrame();
        CHECK(box.Heard == "start Hi ");
        AppStates::Shutdown();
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

    TEST_CASE("JumpTo stays in the other part, and Visit comes back, also after a JumpTo in between") {
        Game game;
        CHECK(RunThrough(Say("A").JumpTo(Str::Shop).Say("Never"), Say("S")) == "start A S end ");
        CHECK(RunThrough(Say("A").Visit(Str::Shop).Say("B"), Say("S")) == "start A S B end ");

        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start").Then(DialogueSteps().Visit("One").Say("Inside")).If("Job", "Open").Say("Last");
        dialogue->AddPart("One").Say("One").JumpTo("Two").Say("Never");
        dialogue->AddPart("Two").Visit("Three").Say("Two");
        dialogue->AddPart("Three").Say("Three");

        TalkBox box;
        Talk talk = Scenes::GetCurrent()->StartDialogue(dialogue);
        do RunTalkFrame();
        while (talk.NextLine());
        CHECK(box.Heard == "start One Three Two Inside Last end ");
    }

    TEST_CASE("The steps of an answer come before its JumpTo, and a list of questions comes back until none is left") {
        Game game;
        const DialogueSteps steps = Read(R"(
- Answers:
    - { Say: "Who?", If: { Job: Open }, Set: { Job: Done }, Then: [{ Say: Smith }] }
    - { Say: Buy, If: { Gold: 0 }, Add: { Gold: 1 }, Then: [{ Say: Here }], Visit: Shop }
  JumpTo: Start
- Say: Bye
)");

        TalkBox box;
        const Talk talk = StartTalk(steps, Say("Sold"));
        do RunTalkFrame();
        while (talk.Pick(0) || talk.NextLine());
        CHECK(box.Heard == "start  ?Who? ?Buy Smith Smith ?Buy Here Sold Bye end ");
    }

    TEST_CASE("JumpTo is the last that a step does, and an answer can have its own") {
        Game game;
        TalkBox box;
        const Listener changed = Events::Listen<VariableChanged>([&](const VariableChanged& change) { box.Heard += change.Name + " "; });
        const Listener sent = Events::Listen<DialogueSent>([&](const DialogueSent& message) { box.Heard += message.Is("Bell") ? "bell " : ""; });

        const Talk talk = StartTalk(Read("- Answers: [{ Say: In, JumpTo: Shop, Send: Bell, Set: { Gold: 1 } }]\n- Say: Never\n"), Read("- { JumpTo: Start, Send: Bell, Set: { Gold: 2 } }\n- Say: Never\n"));
        RunTalkFrame();
        CHECK(talk.Pick(0));
        RunTalkFrame();
        CHECK(box.Heard == "start  ?In Gold bell Gold bell  ?In ");
    }

    TEST_CASE("End stands on a line or an answer too, and is the last that happens there") {
        Game game;
        TalkBox box;
        const Listener sent = Events::Listen<DialogueSent>([&](const DialogueSent& message) { box.Heard += message.Is("Bell") ? "bell " : ""; });
        const DialogueSteps steps = Read(R"(
- { Say: Rich, If: { Gold: ">= 20" }, End: true }
- Answers:
    - { Say: Bye, If: { Job: Done }, End: true, Then: [{ Say: Farewell }], Visit: Shop, Send: Bell }
    - { Say: Hm, If: { Job: Open } }
- { Then: [{ Say: Go }], If: { Job: Open }, End: true }
- Say: Never
)");
        const auto run = [&] {
            box.Heard.clear();
            const Talk talk = StartTalk(steps, Read("- { Say: Inside, End: true }\n- Say: Never\n"));
            do RunTalkFrame();
            while (talk.Pick(0) || talk.NextLine());
            return box.Heard;
        };

        CHECK(run() == "start  ?Hm Go end ");
        Game::GetValues().Set("Job", "Done");
        CHECK(run() == "start  ?Bye bell Farewell Inside end ");
        Game::GetValues().Set(Str::Gold, 20);
        CHECK(run() == "start Rich end ");

        box.Heard.clear();
        CHECK(StartTalk(steps).Skip());
        RunTalkFrame();
        CHECK(box.Heard == "start end ");
    }

    TEST_CASE("Only the steps of one frame count as a circle") {
        Game game;
        DialogueSteps steps;
        for (const char* line : { "One", "Two" }) {
            for (int i = 0; i < 6000; i++)
                steps.Step().Set("Job", line);
            steps.Say(line);
        }

        const ErrorLog log;
        CHECK(RunThrough(steps) == "start One Two end ");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A missing part and a circle are an error with the part, and the talk ends there") {
        Game game;
        {
            const ErrorLog log;
            CHECK(RunThrough(Say("A").JumpTo("Shpo").Say("Never")) == "start A end ");
            REQUIRE(log.Errors.size() == 2);
            CHECK(log.Errors[0].find("Smith, made in code: the part Start, step 1 (Say, JumpTo): there is no part Shpo, so the talk ends there. Did you mean Shop?") != std::string::npos);
            CHECK(log.Errors[1].find("Smith has no part Shpo, so the talk ends in the part Start") != std::string::npos);
        }

        const ErrorLog log;
        CHECK(RunThrough(DialogueSteps().JumpTo(Str::Shop), DialogueSteps().JumpTo(Str::Shop)) == "start end ");
        CHECK(RunThrough(DialogueSteps().Visit("Start")) == "start end ");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Smith ran 10000 steps without a line or an answer, and is now in the part Shop") != std::string::npos);
    }

    TEST_CASE("In another dialogue its own parts count, and it can go back to the first one") {
        Game game;
        const std::string ids[] = { "11111111-3b54-4a86-9e0d-5c1b8a7f6e23", "22222222-3b54-4a86-9e0d-5c1b8a7f6e23" };
        const auto save = [&](const std::string& name, const std::string& id, const std::string& parts) {
            REQUIRE(SaveFile(game.Folder / ("assets/" + name + ".thebble"), "Thebble: 1\nType: Dialogue\nId: " + id + "\nTypeVersion: 1\nCodeName: " + name + "\nData:\n  Parts:\n" + parts));
        };
        save("Smith", ids[0], "    Start: [{ Visit: { Dialogue: " + ids[1] + ", Part: Chat } }, { Say: Back }]\n    Tea: [{ Say: Tea }]\n");
        save("Chat", ids[1], "    Start: []\n    Chat: [{ Say: Rain }, { Visit: Tea }, { JumpTo: { Dialogue: " + ids[0] + ", Part: Tea } }]\n    Tea: [{ Say: Coffee }]\n");
        REQUIRE(AssetManager::Open(game.Folder.Path(), "raw"));

        const ErrorLog log;
        TalkBox box;
        Talk talk = Scenes::GetCurrent()->StartDialogue("Smith");
        do RunTalkFrame();
        while (talk.NextLine());
        CHECK(box.Heard == "start Rain Coffee Tea Back end ");
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Another dialogue that changes while the talk runs counts for the next talk") {
        Game game;
        const std::string id = "22222222-3b54-4a86-9e0d-5c1b8a7f6e23";
        REQUIRE(SaveFile(game.Folder / "assets/Chat.thebble", "Thebble: 1\nType: Dialogue\nId: " + id + "\nTypeVersion: 1\nCodeName: Chat\nData:\n  Parts:\n    Chat: [{ Say: Rain }]\n"));
        REQUIRE(AssetManager::Open(game.Folder.Path(), "raw"));

        const std::string visit = "- Visit: { Dialogue: " + id + ", Part: Chat }\n";
        const Ref<Dialogue> chat = AssetManager::Load<Dialogue>("Chat");
        const Talk talk = StartTalk(Read((visit + visit).c_str()));
        TalkBox box;
        RunTalkFrame();
        chat->AddPart("Chat").Say("Sun");
        while (talk.NextLine())
            RunTalkFrame();
        CHECK(box.Heard == "start Rain Rain end ");
    }

    TEST_CASE("Lines, answers and reasons show variables and what the game answers") {
        Game game;
        Dialogues::AddQuestion("LapsLeft", [](const Talk&) { return 3; });
        Game::GetValues().Set(Str::Gold, 5);
        const std::vector<Answer> answers = { Answer("Buy for {Gold}"), Answer("Race").If("LapsLeft", 0).Reason("({LapsLeft} left)") };

        const ErrorLog log;
        TalkBox box;
        Talk talk = StartTalk(Say("{Gold:1} coins, {Job}").Answers(answers).Say("{Lever} and {Glod}"));
        RunTalkFrame();
        CHECK(box.Heard == "start 5.0 coins, Open ?Buy for 5 -Race(3 left) ");
        CHECK(log.Errors.empty());

        CHECK(talk.Pick(0));
        RunTalkFrame();
        CHECK(talk.GetLine().Words.Get() == "{Lever} and {Glod}");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Smith: Lever is true or false, and can't be shown in words") != std::string::npos);
        CHECK(log.Errors[1].find("{Glod} in \"{Lever} and {Glod}\" is no value, action or input. Did you mean {Gold}?") != std::string::npos);
    }

    TEST_CASE("When a question in a line stops the talk, the line isn't said and no name is missing") {
        Game game;
        TalkBox box;
        int asked = 0;
        Dialogues::AddQuestion("StopsIt", [](const Talk& talk) {
            talk.Stop();
            return 1;
        });
        Dialogues::AddQuestion("Counts", [&](const Talk&) { return ++asked; });

        const ErrorLog log;
        StartTalk(Say("{StopsIt} and {Counts}").Answers({ Answer("In").If("Counts", 1) }));
        RunTalkFrame();
        StartTalk(DialogueSteps().Answers({ Answer("In {StopsIt}"), Answer("Out").If("Counts", 1).Reason("{Gold}") }));
        RunTalkFrame();
        CHECK(box.Heard == "start stopped start stopped ");
        CHECK(asked == 0);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("One made in code is checked when it starts, and each mistake is told once") {
        Game game;
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Radio");
        dialogue->AddPart("Start").Say("Hi").If("Gld", Compare::NotEqual, 3).Step().Set(Str::Gold, "many").Then(Say("Never")).Step().Add("Job", "Done")
            .Answers({ Answer("Never") }).If("Job", "Open").Else(Say("Never")).Say("Last");

        const ErrorLog log;
        for (int i = 0; i < 2; i++) {
            TalkBox box;
            const Talk talk = Scenes::GetCurrent()->StartDialogue(dialogue);
            do RunTalkFrame();
            while (talk.NextLine());
            CHECK(box.Heard == "start Last end ");
        }

        const std::string expected[] = {
            "Radio, made in code: the part Start, step 3 (Then): a step is left out, because Then needs If",
            "the part Start, step 4 (Add): a step is left out, because Job can only be added to with a number",
            "the part Start, step 5 (Answers, If, Else): a step is left out, because Answers can't stand in one step with Else",
            "the part Start, step 1 (Say, If): Gld isn't a known variable. Did you mean Gold?",
            "the part Start, step 2 (Set): Gold is a whole number, and can't be set to a text"
        };
        REQUIRE(log.Errors.size() >= std::size(expected));
        for (size_t i = 0; i < std::size(expected); i++)
            CHECK(log.Errors[i].find(expected[i]) != std::string::npos);
    }

    TEST_CASE("Lines that nobody hears are one warning for the dialogue") {
        Game game;
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Hermit");
        dialogue->AddPart("Start").Say("Hi").Say("Bye");

        const WarningLog log;
        const Talk talk = Scenes::GetCurrent()->StartDialogue(dialogue);
        RunTalkFrame();
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(talk.GetLine().Words.Get() == "Bye");
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Hermit waits at a line, but nothing hears DialogueSaid") != std::string::npos);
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

    TEST_CASE("After a question that stops the talk, the rest of the same If isn't asked") {
        Game game;
        int asked = 0;
        Dialogues::AddQuestion("StopsIt", [](const Talk& talk) {
            talk.Stop();
            return true;
        });
        Dialogues::AddQuestion("Counts", [&](const Talk&) { return ++asked; });

        CHECK(RunThrough(Say("Never").If("StopsIt", true).If("Counts", 1)) == "start stopped ");
        CHECK(asked == 0);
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
