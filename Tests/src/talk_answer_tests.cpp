#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/RunningTalk.h>

#include "error_log.h"
#include "talk_box.h"

using namespace Thane;

namespace {
    struct Game {
        Game() {
            for (const char* name : { "No", "Yes" })
                Dialogues::AddQuestion(name, [isYes = std::string(name) == "Yes"](const Talk&) { return isYes; });
        }

        ~Game() { Dialogues::Shutdown(); }
    };

    Talk StartTalk(const DialogueSteps& start) {
        const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
        dialogue->SetCodeName("Smith");
        dialogue->AddPart("Start") = start;
        return Dialogues::Start(dialogue, {}, {});
    }

    DialogueSteps Say(const char* words) { return DialogueSteps().Say(words); }
}

TEST_SUITE("Talk answers") {
    TEST_CASE("Answers right after a line come with it, and the picked one runs its steps") {
        Game game;
        TalkBox box;
        const Listener sent = Events::Listen<DialogueSent>([&](const DialogueSent& message) { box.Heard += message.Is("First") ? "first " : message.Is("Last") ? "last " : ""; });
        const DialogueSteps steps = Say("Well?").Answers({ Answer("In").Send("First").Then(Say("Good")), Answer("Out").Notes({ { "Icon", "Door" } }) }).Say("Bye");

        Talk talk = StartTalk(steps);
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?In ?Out ");
        CHECK(talk.GetAnswers().size() == 2);
        CHECK(talk.GetAnswers()[1].Notes.at("Icon") == "Door");
        CHECK_FALSE(talk.NextLine());

        CHECK(talk.Pick(0));
        CHECK_FALSE(talk.Pick(1));
        CHECK_FALSE(talk.NextLine());
        CHECK(talk.GetAnswers().empty());
        CHECK(box.Heard == "start Well? ?In ?Out ");
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?In ?Out first Good ");

        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?In ?Out first Good Bye ");
        talk.Stop();

        box.Heard.clear();
        talk = StartTalk(steps);
        RunTalkFrame();
        CHECK(talk.Pick(1));
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?In ?Out Bye ");
    }

    TEST_CASE("One whose If is false is hidden, or shown with its reason") {
        Game game;
        TalkBox box;
        Talk talk = StartTalk(DialogueSteps().Answers({ Answer("Hidden").If("No", true), Answer("Fix").If("No", true).Reason("(poor)"), Answer("Buy").If("Yes", true).Reason("(poor)") }));
        RunTalkFrame();
        CHECK(box.Heard == "start  -Fix(poor) ?Buy ");

        const ErrorLog log;
        for (int number : { 0, 2, -1 })
            CHECK_FALSE(talk.Pick(number));
        REQUIRE(log.Errors.size() == 3);
        CHECK(log.Errors[0].find("Smith: the answer 0 can't be picked, because its If is false") != std::string::npos);
        CHECK(log.Errors[1].find("Smith: the answer 2 isn't there") != std::string::npos);

        CHECK(talk.Pick(1));
        CHECK_FALSE(talk.Pick(1));
        RunTalkFrame();
        CHECK_FALSE(talk.IsRunning());
        CHECK_FALSE(talk.Pick(1));
        CHECK(log.Errors.size() == 3);
    }

    TEST_CASE("What stands beside the answers happens after the picked one") {
        Game game;
        TalkBox box;
        const Listener sent = Events::Listen<DialogueSent>([&](const DialogueSent& message) { box.Heard += message.Is("Picked") ? "picked " : message.Is("Beside") ? "beside " : ""; });
        const Talk talk = StartTalk(DialogueSteps(ReadSteps(YAML::Load("- { Answers: [{ Say: In, Send: Picked, Then: [{ Say: Good }] }], Send: Beside }\n- Say: Bye\n"))));
        RunTalkFrame();
        CHECK(talk.Pick(0));
        RunTalkFrame();
        CHECK(box.Heard == "start  ?In picked Good ");
        CHECK(talk.NextLine());
        RunTalkFrame();
        CHECK(box.Heard == "start  ?In picked Good beside Bye ");
    }

    TEST_CASE("One that was shown can be picked, although its If is false by now") {
        Game game;
        bool isOpen = true;
        Dialogues::AddQuestion("IsOpen", [&](const Talk&) { return isOpen; });
        const Talk talk = StartTalk(DialogueSteps().Answers({ Answer("In").If("IsOpen", true) }));
        RunTalkFrame();
        isOpen = false;
        CHECK(talk.Pick(0));
    }

    TEST_CASE("When a question stops the talk, nothing more is asked") {
        Game game;
        TalkBox box;
        int asked = 0;
        Dialogues::AddQuestion("StopsIt", [](const Talk& talk) {
            talk.Stop();
            return true;
        });
        Dialogues::AddQuestion("Counts", [&](const Talk&) { return ++asked > 0; });

        StartTalk(Say("Well?").Answers({ Answer("One").If("StopsIt", true), Answer("Two").If("Counts", true) }));
        RunTalkFrame();
        CHECK(box.Heard == "start stopped ");
        CHECK(asked == 0);
    }

    TEST_CASE("If none can be picked, it goes on with the next step") {
        Game game;
        TalkBox box;
        const std::vector<Answer> none = { Answer("Hidden").If("No", true), Answer("Fix").If("No", true).Reason("(poor)") };
        Talk talk = StartTalk(Say("Well?").Answers(none).Answers({ Answer("Yes") }).Answers(none).Say("Bye"));
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?Yes ");
        CHECK(talk.Pick(0));
        RunTalkFrame();
        CHECK(box.Heard == "start Well? ?Yes Bye ");
    }

    TEST_CASE("They come with the line also out of a list, but not past another step, whose If would be asked too early") {
        Game game;
        const auto hear = [](const DialogueSteps& steps) {
            TalkBox box;
            Talk talk = StartTalk(steps);
            RunTalkFrame();
            talk.Stop();
            return box.Heard;
        };

        const std::vector<Answer> yes = { Answer("Yes") };
        CHECK(hear(DialogueSteps().Then(Say("Well?")).If("Yes", true).Answers(yes)) == "start Well? ?Yes stopped ");
        CHECK(hear(Say("Well?").Then(DialogueSteps().Answers(yes)).If("Yes", true)) == "start Well? stopped ");
        CHECK(hear(Say("Well?").Say("Skipped").If("No", true).Answers(yes)) == "start Well? stopped ");
        CHECK(hear(Say("Well?").Set("Gold", 1).Answers(yes)) == "start Well? stopped ");
        CHECK(hear(Say("Well?").Say("Now").Answers(yes)) == "start Well? stopped ");
        CHECK(hear(Say("Well?").Answers({ Answer("No") }).If("No", true).Answers(yes)) == "start Well? ?Yes stopped ");
        CHECK(hear(Say("Well?")) == "start Well? stopped ");
    }

    TEST_CASE("A listener can pick at once, and the line stays while answers come later") {
        Game game;
        TalkBox box;
        const Listener picks = Events::Listen<DialogueSaid>([](const DialogueSaid& said) { CHECK((said.Answers.empty() ? said.Talk.NextLine() : said.Talk.Pick(0))); });
        StartTalk(Say("Well?").Set("Gold", 1).Answers({ Answer("Yes") }).Say("Bye"));
        for (const char* expected : { "start Well? ", "start Well? Well? ?Yes ", "start Well? Well? ?Yes Bye ", "start Well? Well? ?Yes Bye end " }) {
            RunTalkFrame();
            CHECK(box.Heard == expected);
        }
    }
}
