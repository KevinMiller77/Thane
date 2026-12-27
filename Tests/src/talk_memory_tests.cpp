#include <doctest/doctest.h>

#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/RunningTalk.h>

#include "talk_box.h"

using namespace Thane;

namespace {
    struct Game {
        Game() { Dialogues::AddQuestion("No", [](const Talk&) { return false; }); }

        ~Game() {
            Dialogues::Shutdown();
            Storage::Shutdown();
        }
    };

    Ref<Dialogue> MakeSmith(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Smith");
        dialogue->AddPart("Start") = start;
        return dialogue;
    }

    // Goes on after each line, and picks the first answer
    std::string RunThrough(const DialogueSteps& start) {
        TalkBox box;
        const Talk talk = Dialogues::Start(MakeSmith(start), {}, {});
        do RunTalkFrame();
        while (talk.NextLine() || talk.Pick(0));

        return box.Heard;
    }

    DialogueSteps Say(const char* words) { return DialogueSteps().Say(words); }

    void SaveAndLoad(Lifetime lifetime) {
        const YAML::Node saved = YAML::Load(YAML::Dump(Storage::Get(lifetime).Save()));
        Storage::Reset(lifetime);
        REQUIRE(Storage::Get(lifetime).Load(saved));
    }
}

TEST_SUITE("Talk memory") {
    TEST_CASE("Once is over after its lifetime, and not before") {
        Game game;
        const DialogueSteps steps = Say("Talk").Once(Once::ThisTalk).Say("Run").Once(Once::Run).Say("Play").Once(Once::Playthrough).Say("Ever").Once(Once::Profile).Say("Hi");
        CHECK(RunThrough(steps) == "start Talk Run Play Ever Hi end ");
        CHECK(RunThrough(steps) == "start Talk Hi end ");

        Storage::Reset(Lifetime::Run);
        CHECK(RunThrough(steps) == "start Talk Run Hi end ");
        Storage::Reset(Lifetime::Playthrough);
        CHECK(RunThrough(steps) == "start Talk Play Hi end ");
        Storage::Reset(Lifetime::Profile);
        CHECK(RunThrough(steps) == "start Talk Ever Hi end ");
    }

    TEST_CASE("It is in a save, and a new step above or another dialogue doesn't change it") {
        Game game;
        CHECK(RunThrough(Say("Play").Once(Once::Playthrough)) == "start Play end ");
        SaveAndLoad(Lifetime::Playthrough);
        CHECK(RunThrough(Say("New").Say("Play").Once(Once::Playthrough).Say("Other").Once(Once::Playthrough)) == "start New Other end ");

        const Ref<Dialogue> other = MakeSmith(Say("Play").Once(Once::Playthrough));
        other->SetCodeName("Baker");
        TalkBox box;
        Dialogues::Start(other, {}, {});
        RunTalkFrame();
        CHECK(box.Heard == "start Play ");
    }

    TEST_CASE("A line is known by its Name, else by its ID, else by its words") {
        Game game;
        RunThrough(Say("Old").Name("Hello").Once(Once::Run).Say(TextID("Bye")).Once(Once::Run).Say("Same").Once(Once::Run));
        CHECK(RunThrough(Say("New").Name("Hello").Once(Once::Run).Say("Same").Once(Once::Run).Say("Old").Once(Once::Run).Say("Bye").Once(Once::Run)) == "start Old end ");
    }

    TEST_CASE("Only what happened is used up: a step whose If was true, with its steps, but not one whose Else ran") {
        Game game;
        const DialogueSteps steps = DialogueSteps()
            .Then(Say("Then")).If("No", false).Once(Once::Run).Name("One").Else(Say("Never"))
            .Then(Say("Never")).If("No", true).Once(Once::Run).Name("Two").Else(Say("Else"));
        CHECK(RunThrough(steps) == "start Then Else end ");
        CHECK(RunThrough(steps) == "start Else end ");
    }

    TEST_CASE("A list of questions comes back until each was asked, and one used up is hidden, also with a reason") {
        Game game;
        const DialogueSteps steps = DialogueSteps().Answers({
            Answer("Who?").Once(Once::ThisTalk).Then(Say("Smith")).JumpTo("Start"),
            Answer("Where?").If("No", false).Reason("(no)").Once(Once::ThisTalk).Then(Say("Here")).JumpTo("Start") }).Say("Bye");
        CHECK(RunThrough(steps) == "start  ?Who? ?Where? Smith Smith ?Where? Here Bye end ");
        CHECK(RunThrough(steps) == "start  ?Who? ?Where? Smith Smith ?Where? Here Bye end ");
    }

    TEST_CASE("Answers are used up when one is picked or when their time is over, but not while they wait") {
        Game game;
        const DialogueSteps steps = Say("Well?").Answers({ Answer("In") }).Seconds(0.01f).Once(Once::Run).Name("Door").Say("Late");
        TalkBox box;
        const Talk stopped = Dialogues::Start(MakeSmith(steps), {}, {});
        RunTalkFrame();
        stopped.Stop();
        box.Heard.clear();

        Dialogues::Start(MakeSmith(steps), {}, {});
        RunTalkFrame();
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?In Late ");
        CHECK(RunThrough(steps) == "start Well? Late end ");
    }

    TEST_CASE("WasPicked is for the playthrough, and WasSeen only for a dialogue that remembers its lines") {
        Game game;
        TalkBox box;
        const Ref<Dialogue> dialogue = MakeSmith(Say("Well?").Answers({ Answer("In"), Answer("Out") }));
        const auto start = [&] {
            const Talk talk = Dialogues::Start(dialogue, {}, {});
            RunTalkFrame();
            return talk;
        };

        const Talk first = start();
        CHECK_FALSE(first.GetAnswers()[0].WasPicked);
        CHECK(first.Pick(0));
        SaveAndLoad(Lifetime::Playthrough);

        const Talk second = start();
        CHECK(second.GetAnswers()[0].WasPicked);
        CHECK_FALSE(second.GetAnswers()[1].WasPicked);
        CHECK_FALSE(second.GetLine().WasSeen);

        dialogue->SetRemembersLines(true);
        CHECK_FALSE(start().GetLine().WasSeen);
        SaveAndLoad(Lifetime::Playthrough);
        CHECK(start().GetLine().WasSeen);

        Storage::Reset(Lifetime::Playthrough);
        const Talk last = start();
        CHECK_FALSE(last.GetLine().WasSeen);
        CHECK_FALSE(last.GetAnswers()[0].WasPicked);
    }
}
