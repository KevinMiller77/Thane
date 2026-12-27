#include <doctest/doctest.h>

#include <string>

#include <Thane.h>

#include "error_log.h"
#include "talk_box.h"

using namespace Thane;

namespace {
    Str( Cave );
    Str( Lake );

    struct Game {
        Game() {
            Scenes::Use({ { Str::Cave, [](Scene&) {} }, { Str::Lake, [](Scene&) {} } }, Scenes::GetID(Str::Cave));
            Scenes::Start();
            Scenes::ApplySwitch();
        }

        ~Game() {
            Dialogues::Shutdown();
            Scenes::Shutdown();
        }
    };

    Ref<Dialogue> MakeDialogue(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start") = start;
        return dialogue;
    }

    Talk StartInScene(const DialogueSteps& start, const TalkOptions& options = {}) {
        return Scenes::GetCurrent()->StartDialogue(MakeDialogue(start), options);
    }
}

TEST_SUITE("Talk") {
    TEST_CASE("Each line waits for NextLine, and the first one comes in the same frame") {
        Game game;
        TalkBox box;
        const Talk talk = StartInScene(DialogueSteps().Say("Smith", "Hello").Notes({ { "Mood", "Angry" } }).Say("Bye"), { .OnDone = [&] { box.Heard += "done "; } });
        CHECK(talk.IsRunning());
        CHECK(box.Heard.empty());
        CHECK_FALSE(talk.NextLine());

        RunTalkFrame();
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello ");
        CHECK(box.Last == talk);
        CHECK(talk.GetLine().Notes.at("Mood") == "Angry");

        CHECK(talk.NextLine());
        CHECK_FALSE(talk.NextLine());
        CHECK(box.Heard == "start Smith:Hello ");
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello Bye ");

        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello Bye end done ");

        CHECK_FALSE(talk.IsRunning());
        CHECK_FALSE(talk.NextLine());
        CHECK(talk.GetLine().Words.Get().empty());
        talk.Stop();
        CHECK_FALSE(Talk().NextLine());
        CHECK(box.Heard == "start Smith:Hello Bye end done ");
    }

    TEST_CASE("Stop ends it at once, without OnDone, also from a listener") {
        Game game;
        TalkBox box;
        int done = 0;
        const TalkOptions options { .OnDone = [&] { done++; } };
        Talk talk = StartInScene(DialogueSteps().Say("Hello"), options);
        RunTalkFrame();
        talk.Stop();
        CHECK(box.Heard == "start Hello stopped ");

        box.Heard.clear();
        StartInScene(DialogueSteps().Say("Hello"), options).Stop();
        RunTalkFrame();
        CHECK(box.Heard.empty());

        const Listener stops = Events::Listen<DialogueStarted>([](const DialogueStarted& started) { started.Talk.Stop(); });
        StartInScene(DialogueSteps().Say("Hello"), options);
        RunTalkFrame();
        CHECK(box.Heard == "start stopped ");
        CHECK(done == 0);
    }

    TEST_CASE("When the game closes, a Talk that it still holds is over, and its OnDone is let go") {
        Game game;
        TalkBox box;
        const Ref<int> held = CreateRef<int>(0);
        const Talk talk = StartInScene(DialogueSteps().Say("Hello"), { .OnDone = [held] { (*held)++; } });
        RunTalkFrame();
        CHECK(held.use_count() > 1);

        Dialogues::Shutdown();
        CHECK(held.use_count() == 1);
        CHECK_FALSE(talk.IsRunning());
        talk.Stop();
        CHECK(box.Heard == "start Hello ");
    }

    TEST_CASE("A listener can go on or start another one, and that counts in the next frame") {
        Game game;
        TalkBox box;
        const Listener goesOn = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK(said.Talk.NextLine()); });
        const Listener again = Events::Listen<DialogueEnded>([](const DialogueEnded&) { StartInScene(DialogueSteps().End()); });

        StartInScene(DialogueSteps().Say("A").Say("B").End().Say("C"));
        for (const char* expected : { "start A ", "start A B ", "start A B end ", "start A B end start end " }) {
            RunTalkFrame();
            CHECK(box.Heard == expected);
        }
    }

    TEST_CASE("Two at once each have their own, also of the same dialogue, and a change counts for the next one") {
        Game game;
        TalkBox box;
        const Ref<Dialogue> dialogue = MakeDialogue(DialogueSteps().Say("A").Say("B"));
        dialogue->SetNotes({ { "Box", "Radio" } });
        Talk one = Scenes::GetCurrent()->StartDialogue(dialogue);
        Talk other = Scenes::GetCurrent()->StartDialogue(dialogue);
        RunTalkFrame();
        CHECK(box.Heard == "start A start A ");

        dialogue->AddPart("Start") = DialogueSteps().Say("New");
        CHECK(one.NextLine());
        RunTalkFrame();
        CHECK(one.GetLine().Words.Get() == "B");
        CHECK(other.GetLine().Words.Get() == "A");
        CHECK(one.GetNotes().at("Box") == "Radio");
        CHECK_FALSE(one == other);
    }

    TEST_CASE("The scene goes, and its talks end with it") {
        Game game;
        TalkBox box;
        const Entity smith = Scenes::GetCurrent()->CreateEntity("Smith");
        const Talk talk = StartInScene(DialogueSteps().Say("Smith", "Hello").Say("Bye"), { .Speakers = { { "Smith", smith } } });
        RunTalkFrame();
        CHECK(talk.GetLine().SpeakerEntity == smith);

        REQUIRE(Scenes::Switch(Str::Lake));
        Scenes::ApplySwitch();
        CHECK_FALSE(talk.IsRunning());
        CHECK(box.Heard == "start Smith:Hello ");
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello stopped ");
    }

    TEST_CASE("A speaker that is removed isn't in the line any more, nor in the next one") {
        Game game;
        TalkBox box;
        const Entity smith = Scenes::GetCurrent()->CreateEntity("Smith");
        const Talk talk = StartInScene(DialogueSteps().Say("Smith", "Hello").Say("Smith", "Bye"), { .Speakers = { { "Smith", smith } } });
        RunTalkFrame();
        CHECK(talk.GetLine().SpeakerEntity == smith);

        Scenes::GetCurrent()->RemoveEntity(smith);
        CHECK_FALSE(talk.GetLine().SpeakerEntity);
        CHECK(talk.GetLine().Speaker == "Smith");

        const Listener listener = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK_FALSE(said.Line.SpeakerEntity); });
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Hello Smith:Bye ");
    }

    TEST_CASE("Nor is it in answers that come after its line, without one of their own") {
        Game game;
        TalkBox box;
        const Entity smith = Scenes::GetCurrent()->CreateEntity("Smith");
        const Talk talk = StartInScene(DialogueSteps().Say("Smith", "Goodbye").Send("Leave").Answers({ Answer("Wait") }), { .Speakers = { { "Smith", smith } } });
        RunTalkFrame();

        const Listener leaves = Events::Listen<DialogueSent>([&](const DialogueSent& sent) {
            if (sent.Is("Leave"))
                Scenes::GetCurrent()->RemoveEntity(smith);
        });
        const Listener said = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK_FALSE(said.Line.SpeakerEntity); });
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Smith:Goodbye Smith:Goodbye ?Wait ");
    }

    TEST_CASE("Without a Start, or without a dialogue, it doesn't start") {
        Game game;
        TalkBox box;
        const ErrorLog log;
        const Ref<Dialogue> noStart = CreateRef<Dialogue>();
        noStart->AddPart("Shop").Say("Hello");

        CHECK_FALSE(Scenes::GetCurrent()->StartDialogue(noStart).IsRunning());
        CHECK_FALSE(Scenes::GetCurrent()->StartDialogue(Ref<Dialogue>()).IsRunning());
        CHECK_FALSE(Scenes::GetCurrent()->StartDialogue("Smih").IsRunning());
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[0].find("has no part Start, so it doesn't start") != std::string::npos);
        CHECK(log.Errors[1].find("is null") != std::string::npos);
        CHECK(log.Errors[2].find("Smih") != std::string::npos);

        RunTalkFrame();
        CHECK(box.Heard.empty());
    }
}
