#include <doctest/doctest.h>

#include <functional>
#include <optional>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/RunningTalk.h>

#include "error_log.h"
#include "talk_box.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    struct Game {
        TalkBox Box;
        std::function<void(const DialogueSent&)> OnWalk = [](const DialogueSent&) {};
        std::optional<DialogueSent> Walk;
        int Done = 0;

        Listener OnSent = Events::Listen<DialogueSent>([this](const DialogueSent& sent) {
            if (!sent.Is("Walk") && !sent.Is("Bell"))
                return;

            Box.Heard += sent.Is("Walk") ? "walk" : "bell";
            Box.Heard += sent.IsSkipping ? "! " : " ";
            if (!sent.Is("Walk"))
                return;

            Walk = sent;
            OnWalk(sent);
        });

        ~Game() {
            Dialogues::Shutdown();
            Storage::Shutdown();
        }

        Talk Start(const DialogueSteps& start, bool remembersLines = false) {
            const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
            dialogue->SetCodeName("Smith");
            dialogue->SetRemembersLines(remembersLines);
            dialogue->AddPart("Start") = start;
            dialogue->AddPart("Shop").Say("Shop");
            return Dialogues::Start(dialogue, {}, { .OnDone = [this] { Done++; } });
        }

        std::string RunFrame() {
            Box.Heard.clear();
            RunTalkFrame();
            return Box.Heard;
        }
    };

    DialogueSteps Say(const char* words) { return DialogueSteps().Say(words); }

    DialogueSteps Read(const char* steps) { return DialogueSteps(ReadSteps(YAML::Load(steps))); }
}

TEST_SUITE("Talk skip") {
    TEST_CASE("A message that waits holds all after it until its Done, also its own JumpTo") {
        Game game;
        const Talk talk = game.Start(Read("- { Send: Walk, Waits: true, JumpTo: Shop }\n- Say: Never\n"));
        CHECK(game.RunFrame() == "start walk ");
        CHECK(game.RunFrame().empty());
        CHECK(talk.GetSecondsLeft() == 0.0f);
        CHECK_FALSE(talk.NextLine());
        CHECK(game.RunFrame().empty());

        CHECK(game.Walk->Done());
        CHECK_FALSE(game.Walk->Done());
        CHECK(game.RunFrame() == "Shop ");
    }

    TEST_CASE("With Stop, Skip ends any talk, wherever it is") {
        for (int lines : { 0, 1, 2 }) {
            CAPTURE(lines);
            Game game;
            const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
            dialogue->SetCodeName("Smith");
            dialogue->AddPart("Start") = Say("Hi").Say("Well?").Answers({ Answer("Yes") });
            const Talk talk = Dialogues::Start(dialogue, {}, { .OnDone = [&] { game.Done++; }, .WhenSkipped = TalkSkip::Stop });
            for (int i = 0; i < lines; i++) {
                game.RunFrame();
                talk.NextLine();
            }

            game.Box.Heard.clear();
            CHECK(talk.Skip());
            CHECK_FALSE(talk.IsRunning());
            CHECK_FALSE(talk.Skip());
            CHECK(game.Box.Heard == (lines == 0 ? "" : "stopped "));
            CHECK(game.RunFrame().empty());
            CHECK(game.Done == 0);
        }
    }

    TEST_CASE("Done ends the wait of its own message, and not that of a later one or of a line") {
        Game game;
        const Talk talk = game.Start(DialogueSteps().SendAndWait("Walk").Step().SendAndWait("Walk").Say("Here"));
        game.RunFrame();
        const DialogueSent first = *game.Walk;
        CHECK(first.Done());
        CHECK(game.RunFrame() == "walk ");
        CHECK_FALSE(first.Done());

        CHECK(game.Walk->Done());
        CHECK(game.RunFrame() == "Here ");
        CHECK_FALSE(game.Walk->Done());
        CHECK(talk.IsRunning());

        game.Start(DialogueSteps().Send("Walk").Say("There"));
        game.RunFrame();
        CHECK_FALSE(game.Walk->Done());
    }

    TEST_CASE("One on an answer holds the steps of the answer") {
        Game game;
        const Talk talk = game.Start(DialogueSteps().Answers({ Answer("In").SendAndWait("Walk").Then(Say("Here")) }).Say("Bye"));
        game.RunFrame();
        CHECK(talk.Pick(0));
        CHECK(game.RunFrame() == "walk ");
        CHECK(game.Walk->Done());
        CHECK(game.RunFrame() == "Here ");
        CHECK(talk.NextLine());
        CHECK(game.RunFrame() == "Bye ");
    }

    TEST_CASE("Whoever hears it can go on at once, and that counts in the next frame") {
        Game game;
        game.OnWalk = [](const DialogueSent& sent) { CHECK(sent.Done()); };
        game.Start(DialogueSteps().SendAndWait("Walk").Say("Here"));
        CHECK(game.RunFrame() == "start walk ");
        CHECK(game.RunFrame() == "Here ");
    }

    TEST_CASE("If nobody asks for it, it doesn't wait, and a warning says so") {
        Game game;
        const WarningLog log;
        game.Start(DialogueSteps().SendAndWait("Wlak").Say("Here"));
        CHECK(game.RunFrame() == "start Here ");
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("sends Wlak in the part Start, and nobody asks for it") != std::string::npos);
    }

    TEST_CASE("Skip runs on to the next answers, which come with the line above them") {
        Game game;
        const Talk talk = game.Start(Say("A").Seconds(5.0f).Say("B").Seconds(5.0f).Send("Bell").Step().SendAndWait("Walk").Say("C").Answers({ Answer("In") }).Say("Bye"));
        game.RunFrame();
        CHECK(talk.Skip());
        CHECK(game.Box.Heard == "start A ");
        CHECK(game.RunFrame() == "bell! walk! ");
        CHECK(game.RunFrame().empty());
        CHECK(game.Walk->Done());
        CHECK(game.RunFrame() == "C ?In ");
        CHECK(talk.GetSecondsLeft() == 0.0f);

        CHECK_FALSE(talk.Skip());
        CHECK(talk.Pick(0));
        CHECK(game.RunFrame() == "Bye ");
    }

    TEST_CASE("Whoever hears a message in a skipped talk can end its wait at once, and one that nobody asks for doesn't wait") {
        Game game;
        const WarningLog log;
        game.OnWalk = [](const DialogueSent& sent) { CHECK(sent.Done()); };
        CHECK(game.Start(DialogueSteps().SendAndWait("Wlak").Step().SendAndWait("Walk").Say("A").Send("Bell")).Skip());
        CHECK(game.RunFrame() == "start walk! ");
        CHECK(game.RunFrame() == "bell! end ");
    }

    TEST_CASE("Whoever hears a line can skip the rest at once") {
        Game game;
        const Listener skips = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK(said.Talk.Skip()); });
        game.Start(Say("A").Send("Bell").Say("B"));
        CHECK(game.RunFrame() == "start A ");
        CHECK(game.RunFrame() == "bell! end ");
        CHECK(game.Done == 1);
    }

    TEST_CASE("Whoever hears a message that waits can stop the talk") {
        Game game;
        game.OnWalk = [](const DialogueSent& sent) { sent.Talk.Stop(); };
        const Talk talk = game.Start(Read("- { Send: Walk, Waits: true, JumpTo: Shop }\n"));
        CHECK(game.RunFrame() == "start walk stopped ");
        CHECK_FALSE(game.Walk->Done());
        CHECK(game.RunFrame().empty());
        CHECK(game.Done == 0);
    }

    TEST_CASE("Without answers it runs to the end, and then it is done") {
        Game game;
        const Talk talk = game.Start(Say("A").Say("B").Visit("Shop").Send("Bell"));
        game.RunFrame();
        CHECK(talk.Skip());
        CHECK(game.RunFrame() == "bell! end ");
        CHECK(game.Done == 1);
        CHECK_FALSE(talk.Skip());
        CHECK_FALSE(Talk().Skip());
    }

    TEST_CASE("It works before the first line, and while a message waits") {
        Game game;
        const Talk talk = game.Start(Say("A").Answers({ Answer("In").SendAndWait("Walk").Then(Say("Here")) }).Say("Bye"));
        CHECK(talk.Skip());
        CHECK(game.RunFrame() == "start A ?In ");
        CHECK(talk.Pick(0));
        CHECK(game.RunFrame() == "walk ");
        CHECK(talk.Skip());
        CHECK(game.RunFrame().empty());
        CHECK(game.Walk->Done());
        CHECK(game.RunFrame() == "end ");
    }

    TEST_CASE("A line that was skipped is used up, but wasn't seen") {
        Game game;
        const DialogueSteps steps = Say("A").Say("B").Once(Once::Run).Say("C");
        CHECK(game.Start(steps, true).Skip());
        game.RunFrame();

        const Talk talk = game.Start(steps, true);
        CHECK(game.RunFrame() == "start A ");
        CHECK_FALSE(talk.GetLine().WasSeen);
        CHECK(talk.NextLine());
        CHECK(game.RunFrame() == "C ");
    }

    TEST_CASE("Going round while it skips is found as well") {
        Game game;
        const Talk talk = game.Start(Say("A").JumpTo("Start"));
        game.RunFrame();
        CHECK(talk.Skip());

        const ErrorLog log;
        CHECK(game.RunFrame() == "end ");
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("while it was skipped, and didn't come to answers or its end, and is now in the part Start") != std::string::npos);
    }
}
