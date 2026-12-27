#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/RunningTalk.h>
#include <Utils/Random.h>

#include "talk_box.h"
#include "warning_log.h"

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

    TEST_CASE("In code an effect belongs to the line before it, and Step begins one that is there every time") {
        Game game;
        std::string bells;
        const Listener hears = Events::Listen<DialogueSent>([&](const DialogueSent& sent) { bells += sent.Is("Bell") ? "bell " : ""; });

        const DialogueSteps together = Say("Hello").Once(Once::Run).Send("Bell").Say("Bye");
        CHECK(RunThrough(together) == "start Hello Bye end ");
        CHECK(RunThrough(together) == "start Bye end ");
        CHECK(bells == "bell ");

        bells.clear();
        const DialogueSteps apart = Say("Hi").Once(Once::Run).Step().Send("Bell").Say("Bye");
        CHECK(RunThrough(apart) == "start Hi Bye end ");
        CHECK(RunThrough(apart) == "start Bye end ");
        CHECK(bells == "bell bell ");
    }

    TEST_CASE("One made in code without a name warns once if a save has to know it again") {
        Game game;
        const auto countWarnings = [](const DialogueSteps& steps, const std::string& name = {}, bool remembersLines = false) {
            const WarningLog log;
            for (int i = 0; i < 2; i++) {
                const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
                dialogue->SetCodeName(name);
                dialogue->SetRemembersLines(remembersLines);
                dialogue->AddPart("Start") = steps;
                for (int talk = 0; talk < 2; talk++)
                    Dialogues::Start(dialogue, {}, {}).Stop();
            }

            return std::count_if(log.Warnings.begin(), log.Warnings.end(), [](const std::string& warning) { return warning.find("has no name") != std::string::npos; });
        };

        const DialogueSteps ever = Say("Hi").Once(Once::Profile);
        CHECK(countWarnings(ever, "Smith") == 0);
        CHECK(countWarnings(ever) == 1);
        CHECK(countWarnings(Say("Hi").Once(Once::Run)) == 0);
        CHECK(countWarnings(Say("Hello"), "", true) == 1);
        CHECK(countWarnings(DialogueSteps().Answers({ Answer("In").Once(Once::Playthrough) })) == 1);
        CHECK(countWarnings(DialogueSteps().Answers({ Answer("In").Then(Say("Bye").Once(Once::Profile)) })) == 1);
        CHECK(countWarnings(DialogueSteps().OneOf({ Say("A"), Say("B") }, PickOrder::Next).Name("Hints")) == 1);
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

    TEST_CASE("Next goes on where it was, also after a save, and stays at the last list") {
        Game game;
        const std::vector<DialogueSteps> lists = { Say("A"), Say("B").Say("C"), Say("D") };
        const DialogueSteps steps = DialogueSteps().OneOf(lists, PickOrder::Next).Name("Hints").Say("Bye");
        CHECK(RunThrough(steps) == "start A Bye end ");
        SaveAndLoad(Lifetime::Playthrough);
        CHECK(RunThrough(Say("New").OneOf(lists, PickOrder::Next).Name("Hints")) == "start New B C end ");
        CHECK(RunThrough(steps) == "start D Bye end ");
        CHECK(RunThrough(steps) == "start D Bye end ");
        CHECK(RunThrough(DialogueSteps().OneOf({ Say("E") }, PickOrder::Next).Name("Hints")) == "start E end ");
    }

    TEST_CASE("Numbers of lists that a broken save has are no numbers of lists") {
        Game game;
        for (const PickOrder order : { PickOrder::Next, PickOrder::Shuffled, PickOrder::Random }) {
            for (const int broken : { -5, 100 }) {
                std::vector<int> played = { broken };
                const int list = PickList(order, 3, played);
                CHECK(list >= 0);
                CHECK(list < 3);
            }
        }
    }

    TEST_CASE("Random never plays a list twice in a row, and plays the same again with the same seed") {
        Game game;
        const DialogueSteps steps = DialogueSteps().OneOf({ Say("A"), Say("B"), Say("C") });
        const auto play = [&] {
            Random::Seed(5);
            Storage::Reset(Lifetime::Run);
            std::string heard;
            for (int i = 0; i < 30; i++)
                heard += RunThrough(steps)[6];

            return heard;
        };

        const std::string heard = play();
        CHECK(heard == play());
        for (size_t i = 1; i < heard.size(); i++)
            CHECK(heard[i] != heard[i - 1]);
        for (char list : { 'A', 'B', 'C' })
            CHECK(heard.find(list) != std::string::npos);

        CHECK(RunThrough(DialogueSteps().OneOf({ Say("Only") })) == "start Only end ");
        CHECK(RunThrough(DialogueSteps().OneOf({ Say("Only") })) == "start Only end ");
    }

    TEST_CASE("Two random ones without a name don't share what they played") {
        Game game;
        const std::vector<DialogueSteps> lists = { Say("A"), Say("B") };
        const DialogueSteps steps = DialogueSteps().OneOf(lists).OneOf(lists);
        const std::string first = RunThrough(steps), second = RunThrough(steps);
        CHECK(first[6] != second[6]);
        CHECK(first[8] != second[8]);
    }

    TEST_CASE("Shuffled plays each list once, then all again, also after a save and with another number of lists") {
        Game game;
        const auto play = [](int count) {
            std::vector<DialogueSteps> lists;
            for (int i = 0; i < count; i++)
                lists.push_back(Say(std::string(1, (char)('A' + i)).c_str()));

            return RunThrough(DialogueSteps().OneOf(lists, PickOrder::Shuffled).Name("Jokes"))[6];
        };

        std::string heard;
        for (int i = 0; i < 40; i++) {
            heard += play(4);
            SaveAndLoad(Lifetime::Playthrough);
        }

        for (size_t round = 0; round < heard.size(); round += 4) {
            for (char list : { 'A', 'B', 'C', 'D' })
                CHECK(heard.substr(round, 4).find(list) != std::string::npos);
            if (round > 0)
                CHECK(heard[round] != heard[round - 1]);
        }

        std::string more;
        for (int i = 0; i < 6; i++)
            more += play(6);
        for (char list : { 'E', 'F' })
            CHECK(more.find(list) != std::string::npos);
        CHECK((play(1) == 'A' && play(1) == 'A'));
    }

    TEST_CASE("What stands beside OneOf happens after the list") {
        Game game;
        const Ref<Dialogue> dialogue = MakeSmith(DialogueSteps(ReadSteps(YAML::Load("- { OneOf: [{ Say: A }], JumpTo: Shop }\n- Say: Never\n"))));
        dialogue->AddPart("Shop").Say("Shop");
        TalkBox box;
        const Talk talk = Dialogues::Start(dialogue, {}, {});
        RunTalkFrame();
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start A Shop ");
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
