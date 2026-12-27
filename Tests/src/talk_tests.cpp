#include <doctest/doctest.h>

#include <string>

#include <Thane.h>

#include "error_log.h"
#include "talk_box.h"

using namespace Thane;

namespace {
    Ref<Dialogue> MakeDialogue(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->AddPart("Start") = start;
        return dialogue;
    }

    struct Game {
        ~Game() { Dialogues::Shutdown(); }
    };

    Talk StartTalk(const DialogueSteps& start) {
        return Dialogues::Start(MakeDialogue(start));
    }
}

TEST_SUITE("Talk") {
    TEST_CASE("Each line waits for NextLine, and the first one comes in the same frame") {
        Game game;
        TalkBox box;
        Talk talk = StartTalk(DialogueSteps().Say("Smith", "Hello").Notes({ { "Mood", "Angry" } }).Say("Bye"));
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
        CHECK(box.Heard == "start Smith:Hello Bye end ");

        CHECK_FALSE(talk.IsRunning());
        CHECK_FALSE(talk.NextLine());
        CHECK(talk.GetLine().Words.Get().empty());
        talk.Stop();
        CHECK_FALSE(Talk().NextLine());
        CHECK(box.Heard == "start Smith:Hello Bye end ");
    }

    TEST_CASE("Stop ends it at once, also from a listener") {
        Game game;
        TalkBox box;
        Talk talk = StartTalk(DialogueSteps().Say("Hello"));
        RunTalkFrame();
        talk.Stop();
        CHECK(box.Heard == "start Hello stopped ");

        box.Heard.clear();
        StartTalk(DialogueSteps().Say("Hello")).Stop();
        RunTalkFrame();
        CHECK(box.Heard.empty());

        const Listener stops = Events::Listen<DialogueStarted>([](const DialogueStarted& started) { started.Talk.Stop(); });
        StartTalk(DialogueSteps().Say("Hello"));
        RunTalkFrame();
        CHECK(box.Heard == "start stopped ");
    }

    TEST_CASE("When the game closes, a Talk that it still holds is over") {
        TalkBox box;
        const Talk talk = StartTalk(DialogueSteps().Say("Hello"));
        RunTalkFrame();
        Dialogues::Shutdown();
        CHECK_FALSE(talk.IsRunning());
        talk.Stop();
        CHECK(box.Heard == "start Hello ");
    }

    TEST_CASE("A listener can go on or start another one, and that counts in the next frame") {
        Game game;
        TalkBox box;
        const Listener goesOn = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK(said.Talk.NextLine()); });
        const Listener again = Events::Listen<DialogueEnded>([](const DialogueEnded&) { StartTalk(DialogueSteps().End()); });

        StartTalk(DialogueSteps().Say("A").Say("B").End().Say("C"));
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
        Talk one = Dialogues::Start(dialogue);
        Talk other = Dialogues::Start(dialogue);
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

    TEST_CASE("Without a Start, or without a dialogue, it doesn't start") {
        Game game;
        TalkBox box;
        const ErrorLog log;
        const Ref<Dialogue> noStart = CreateRef<Dialogue>();
        noStart->AddPart("Shop").Say("Hello");

        CHECK_FALSE(Dialogues::Start(noStart).IsRunning());
        CHECK_FALSE(Dialogues::Start(Ref<Dialogue>()).IsRunning());
        CHECK_FALSE(Dialogues::Start("Smih").IsRunning());
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[0].find("has no part Start, so it doesn't start") != std::string::npos);
        CHECK(log.Errors[1].find("is null") != std::string::npos);
        CHECK(log.Errors[2].find("Smih") != std::string::npos);

        RunTalkFrame();
        CHECK(box.Heard.empty());
    }
}
