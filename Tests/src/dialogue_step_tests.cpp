#include <doctest/doctest.h>

#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Dialogue/DialogueChecker.h>
#include <Dialogue/DialogueReader.h>
#include <Dialogue/DialogueWriter.h>

using namespace Thane;

namespace {
    struct ReadList {
        std::vector<DialogueStep> Steps;
        std::vector<FileMistake> Mistakes;
        std::vector<FileMistake> WrongNames;

        explicit ReadList(const std::string& text) {
            DialogueChecker checker({ "Start", "Shop" });
            Steps = ReadSteps(YAML::Load(text));
            checker.LeaveOutMistakes("Start", Steps);
            Mistakes = checker.GetMistakes();
            WrongNames = checker.GetWrongNames();
        }
    };

    std::string Write(const std::vector<DialogueStep>& steps) {
        YAML::Emitter written;
        written << YAML::Flow << WriteSteps(steps);
        return written.c_str();
    }

    void CheckIsKept(const std::string& step) {
        CAPTURE(step);
        const ReadList read("[" + step + "]");
        CHECK(read.Mistakes.empty());
        CHECK(read.Steps.size() == 1);
        CHECK(Write(read.Steps) == "[" + step + "]");

        const std::string inFile = YAML::Dump(WriteSteps(read.Steps));
        CAPTURE(inFile);
        CHECK(Write(ReadList(inFile).Steps) == "[" + step + "]");
    }

    void CheckMistake(const std::string& text, int line, const std::string& problem) {
        CAPTURE(text);
        const ReadList read(text);
        REQUIRE(read.Mistakes.size() == 1);
        CHECK(read.Mistakes[0].Line == line);
        CAPTURE(read.Mistakes[0].Problem);
        CHECK(read.Mistakes[0].Problem.find(problem) == 0);
    }

    void CheckIsLeftOut(const std::string& step, const std::string& problem) {
        const std::string text = "- { Say: Before }\n- " + step + "\n- { Say: After }\n";
        CheckMistake(text, 2, "a step is left out, because " + problem);

        const ReadList read(text);
        REQUIRE(read.Steps.size() == 2);
        CHECK(read.Steps[1].Say == Text("After"));
    }
}

TEST_SUITE("DialogueStep") {
    TEST_CASE("A line has its words, and somebody who says them") {
        const ReadList read("- { By: Smith, Say: \"You have {Gold} coins.\" }\n- Say: { ID: Welcome, Text: Come in. }\n- Say: Who are you?\n");
        REQUIRE(read.Steps.size() == 3);
        CHECK(read.Steps[0].By == "Smith");
        CHECK(read.Steps[0].Say == Text("You have {Gold} coins."));
        CHECK(read.Steps[1].By.empty());
        CHECK(read.Steps[1].Say->GetID() == "Welcome");
        CHECK(read.Steps[2].Say == Text("Who are you?"));
        CHECK(read.Mistakes.empty());
    }

    TEST_CASE("Variables are set in the order of the file, and the game is told") {
        const ReadList read("- { Set: { PitStop: true, Job: Done }, Add: { Gold: -20 }, Send: OpenShop, Values: { Page: 2 }, Waits: true }\n- { Say: Hi, Send: Wave, Waits: false }\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.Steps.size() == 2);
        const DialogueStep& step = read.Steps[0];
        CHECK_FALSE(step.Say);

        REQUIRE(step.Set.size() == 2);
        CHECK(step.Set[0].Name == "PitStop");
        CHECK(step.Set[0].Value == Variables::Value(true));
        CHECK(step.Set[1].Name == "Job");
        CHECK(step.Set[1].Value == Variables::Value(std::string("Done")));
        REQUIRE(step.Add.size() == 1);
        CHECK(step.Add[0].Value == Variables::Value(-20));

        REQUIRE(step.Send);
        CHECK(step.Send->Name == "OpenShop");
        CHECK(step.Send->Values.Get("Page", 0) == 2);
        CHECK(step.Send->Waits);
        CHECK_FALSE(read.Steps[1].Send->Waits);
    }

    TEST_CASE("An answer has words and effects, and steps that only it runs") {
        const ReadList read("- Answers:\n    - { Say: Show me your swords., Send: OpenShop, Notes: { Icon: Sword } }\n    - Say: Who are you?\n      Then:\n        - { Say: A smith. }\n        - Answers: [{ Say: I see., JumpTo: Shop }]\n  Set: { Asked: true }\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.Steps.size() == 1);
        CHECK(read.Steps[0].Set.size() == 1);

        const std::vector<DialogueAnswer>& answers = read.Steps[0].Answers;
        REQUIRE(answers.size() == 2);
        CHECK(answers[0].Say == Text("Show me your swords."));
        CHECK(answers[0].Send->Name == "OpenShop");
        CHECK(answers[0].Notes.at("Icon") == "Sword");
        CHECK(answers[0].Then.empty());

        REQUIRE(answers[1].Then.size() == 2);
        CHECK(answers[1].Then[0].Say == Text("A smith."));
        CHECK(answers[1].Then[1].Answers[0].JumpTo->Part == "Shop");
    }

    TEST_CASE("Only the answer or the inner step with a mistake is left out") {
        const ReadList read("- Answers:\n    - { Say: One, JumpTwo: Shop }\n    - { JumpTo: Shop }\n    - Two\n    - { Say: Three, Then: { Say: Hi } }\n    - Say: Four\n      Then:\n        - { Sayy: Hi }\n        - { Say: Ho }\n- { Sya: Hi }\n");
        REQUIRE(read.Steps.size() == 1);
        REQUIRE(read.Steps[0].Answers.size() == 1);
        REQUIRE(read.Steps[0].Answers[0].Then.size() == 1);
        CHECK(read.Steps[0].Answers[0].Then[0].Say == Text("Ho"));

        const std::pair<int, const char*> expected[] = {
            { 2, "an answer is left out, because JumpTwo isn't known in it. Did you mean JumpTo?" }, { 3, "an answer is left out, because it needs a Say" }, { 4, "an answer is left out, because it isn't a map" },
            { 5, "an answer is left out, because Then needs a list of steps, each with a - in front of it" }, { 8, "a step is left out, because Sayy isn't known in it" }, { 10, "a step is left out, because Sya isn't known in it" }
        };
        REQUIRE(read.Mistakes.size() == std::size(expected));
        for (size_t i = 0; i < std::size(expected); i++) {
            CAPTURE(read.Mistakes[i].Problem);
            CHECK(read.Mistakes[i].Line == expected[i].first);
            CHECK(read.Mistakes[i].Problem.find(expected[i].second) == 0);
        }

        CheckIsLeftOut("{ Answers: [] }", "Answers needs a list of them");
        CheckIsLeftOut("{ Answers: { Say: Hi } }", "Answers needs a list of them");
        CheckIsLeftOut("{ Say: Hi, Answers: [{ Say: Ho }] }", "Say can't stand in one step with Answers");
    }

    TEST_CASE("If all answers have mistakes, each one is told and the step is left out") {
        const ReadList read("- Answers: [{ Sya: One }, { Say: Two, JumpTwo: Shop }]\n");
        CHECK(read.Steps.empty());
        CHECK(read.Mistakes.size() == 2);
    }

    TEST_CASE("What only a step can have belongs into the Then of an answer") {
        CheckMistake("- Answers:\n    - Say: Bye\n      Seconds: 2\n", 3, "an answer is left out, because Seconds can't stand on an answer. Put it into its Then");
        CheckMistake("- Answers:\n    - Say: Bye\n      By: Smith\n", 3, "an answer is left out, because By can't stand on an answer. Put it into its Then");
        CHECK(ReadList("- Answers: [{ Say: Bye, Then: [{ End: true }] }]").Mistakes.empty());
    }

    TEST_CASE("A step that stands in itself is a mistake, and one that is used twice isn't") {
        CheckMistake("- &start\n  Answers:\n    - Say: Again\n      Then: [*start]\n", 1, "a step is left out, because it stands in itself, and would never end");

        const ReadList twice("- &bye { Say: Bye }\n- Answers: [{ Say: Leave, Then: [*bye] }, { Say: Go, Then: [*bye, *bye] }]\n");
        CHECK(twice.Mistakes.empty());
        CHECK(twice.Steps[1].Answers[1].Then.size() == 2);
    }

    TEST_CASE("A step counts only sometimes, once, or for some seconds") {
        const ReadList read("- { If: { Gold: \">= 20\" }, Once: Run, Say: Rich!, Seconds: 5 }\n- { If: { Gold: 3 }, Then: [{ Say: Three }], Else: [{ Say: Other }, { End: true }] }\n- Answers: [{ Say: Fix it., If: { Gold: 20 }, Reason: Too poor. }]\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.Steps.size() == 3);

        const auto hasGold = [](int gold) { return [gold](const std::string&) { return std::optional<Variables::Value>(gold); }; };
        CHECK(read.Steps[0].If.AreTrue(hasGold(20)));
        CHECK_FALSE(read.Steps[0].If.AreTrue(hasGold(19)));
        CHECK(read.Steps[0].Once == Once::Run);
        CHECK(read.Steps[0].Seconds == 5.0f);

        CHECK(read.Steps[1].Then.size() == 1);
        CHECK(read.Steps[1].Else.size() == 2);
        CHECK_FALSE(read.Steps[1].Once);
        CHECK(read.Steps[2].Answers[0].Reason == Text("Too poor."));
        CHECK_FALSE(read.Steps[2].Answers[0].If.AreTrue(hasGold(19)));
    }

    TEST_CASE("A broken If never lets its step run") {
        for (const char* condition : { "If:", "If: Gold", "If: { Gold: }", "If: { Gold: != 3 }", "If: { Gold: [a, b] }", "If: { Gold: 1, Gold: 2 }", "if: { Gold: 3 }", "Iff: { Gold: 3 }", "If: { Gold: 3 }, If: { Gold: 4 }", "If: [{ Gold: 3 }, Gold]",
                                       "If: {}", "If: []", "If: [{}]", "If: [{ Gold: 3 }, {}]", "If: !{ Gold: 3 }", "If: !Not { Gold: 3 }", "If: { !Not Gold: 3 }" }) {
            CheckIsLeftOut("{ Say: Hi, " + std::string(condition) + " }", "");
            CheckIsLeftOut("{ " + std::string(condition) + ", Then: [{ Say: Hi }], Else: [{ Say: Ho }] }", "");

            const ReadList answers("- Answers: [{ Say: Hi, " + std::string(condition) + " }, { Say: Ho }]");
            CHECK(answers.Mistakes.size() == 1);
            REQUIRE(answers.Steps.size() == 1);
            REQUIRE(answers.Steps[0].Answers.size() == 1);
            CHECK(answers.Steps[0].Answers[0].Say == Text("Ho"));
        }

        CheckIsLeftOut("{ Say: Hi, If: {} }", "If needs a condition, such as { Gold: 3 }");
    }

    TEST_CASE("One of several is a step or a list of them") {
        const ReadList read("- { Name: Hints, Pick: Next, OneOf: [{ Say: One }, [{ Say: Two }, { Say: Three }], { Sayy: Four }] }\n- OneOf: [{ Say: Hi }, { Say: Ho }]\n");
        REQUIRE(read.Steps.size() == 2);
        CHECK(read.Steps[0].Pick == PickOrder::Next);
        REQUIRE(read.Steps[0].OneOf.size() == 3);
        CHECK(read.Steps[0].OneOf[0][0].Say == Text("One"));
        CHECK(read.Steps[0].OneOf[1].size() == 2);
        CHECK(read.Steps[0].OneOf[2].empty());
        CHECK(read.Steps[1].Pick == PickOrder::Random);
        REQUIRE(read.Mistakes.size() == 1);
        CHECK(read.Mistakes[0].Line == 1);

        CheckIsKept("{Name: Hints, Pick: Shuffled, OneOf: [{Say: One}, [{Say: Two}, {Say: Three}], []]}");
        CheckIsKept("{OneOf: [{Say: One}, {Say: Two}]}");
        CheckIsLeftOut("{ OneOf: [{ Say: Hi }], Pick: Next }", "OneOf needs a Name beside it");
        CheckIsLeftOut("{ OneOf: [{ Say: Hi }], Pick: Nxt }", "Pick can't be Nxt. Did you mean Next?");
        CheckIsLeftOut("{ OneOf: { Say: Hi } }", "OneOf needs a list of steps, or of lists of them");
        CheckIsLeftOut("{ OneOf: [] }", "OneOf needs a list of steps");
        CheckIsLeftOut("{ Pick: Next, Say: Hi }", "Pick needs OneOf");
        CheckIsLeftOut("{ OneOf: [{ Say: Hi }], Say: Ho }", "Say can't stand in one step with OneOf");
        CheckMistake("- &one { OneOf: [*one] }\n", 1, "a step is left out, because it stands in itself");
    }

    TEST_CASE("Words that need another one") {
        CheckIsLeftOut("{ Then: [{ Say: Hi }] }", "Then needs If");
        CheckIsLeftOut("{ Else: [{ Say: Hi }] }", "Else needs If");
        CheckIsLeftOut("{ If: { Gold: 3 } }", "it does nothing");
        CheckIsLeftOut("{ If: { Gold: 3 }, Then: { Say: Hi } }", "Then needs a list of steps");
        CheckIsLeftOut("{ If: { Gold: 3 }, Then: [] }", "Then needs a list of steps");
        CheckIsLeftOut("{ If: { Gold: 3 }, Else: [] }", "Else needs a list of steps");
        CheckIsLeftOut("{ If: { Gold: 3 }, Say: Hi, Then: [] }", "Say can't stand in one step with Then");
        CheckIsLeftOut("{ If: { Gold: 3 }, Say: Hi, Else: [] }", "Say can't stand in one step with Else");
        CheckIsLeftOut("{ Once: Run, Set: { A: 1 } }", "Once needs a Name beside it");
        CheckIsLeftOut("{ Once: Run, Say: \"\" }", "Once needs a Name beside it");
        CheckIsLeftOut("{ Once: Playthru, Say: Hi }", "Once can't be Playthru. Did you mean Playthrough?");
        CheckIsLeftOut("{ Seconds: 5, Set: { A: 1 } }", "Seconds needs Say or Answers");
        for (const char* seconds : { "0", "-1", ".inf", ".nan", "soon", "[5]" })
            CheckIsLeftOut("{ Say: Hi, Seconds: " + std::string(seconds) + " }", "Seconds needs a number above 0");

        CHECK(ReadList("- Answers: [{ Say: Hi, Reason: No }]").Mistakes[0].Problem == "an answer is left out, because Reason needs If");
        CHECK(ReadList("- { Once: Run, Say: { ID: Hello } }\n- { Name: Hint, Once: Run, Set: { A: 1 } }").Mistakes.empty());
        CheckMistake("- Say: Hi\n  Seconds: 0\n", 2, "a step is left out, because Seconds needs a number above 0");
    }

    TEST_CASE("Two that remember something can't have one Name") {
        const ReadList read("- { Name: Hint, Once: Run, Say: One }\n- { Name: Hint, Say: Two }\n- Answers:\n    - Say: Three\n      Once: ThisTalk\n      Name: Hint\n- Pick: Next\n  Name: Hint\n  OneOf: [{ Say: Four }]\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.WrongNames.size() == 2);
        CHECK(read.WrongNames[0].Line == 6);
        CHECK(read.WrongNames[0].Problem.find("Hint is already the Name of another one that remembers something") == 0);
        CHECK(read.WrongNames[1].Line == 8);
    }

    TEST_CASE("Two with the same words and the same Once are asked for a Name") {
        const ReadList read("- Answers:\n    - { Say: Yes., Once: Run }\n    - Say: Yes.\n      Once: Run\n- { Say: Yes., Name: Yes., Once: Run }\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.WrongNames.size() == 2);
        CHECK(read.WrongNames[0].Line == 4);
        CHECK(read.WrongNames[0].Problem.find("Yes. is in this dialogue twice with the same Once") == 0);
        CHECK(read.WrongNames[1].Line == 5);
        CHECK(read.Steps[0].Answers.size() == 2);

        for (const char* right : { "- { Say: Yes., Once: Run }\n- { Say: Yes., Once: Profile }\n", "- { Say: Yes., Once: Run }\n- { Say: Yes. }\n",
                                   "- { Say: Yes., Once: Run }\n- { Say: Yes., Name: Other, Once: Run }\n", "- { Say: { ID: One }, Once: Run }\n- { Say: { ID: Two }, Once: Run }\n" }) {
            CAPTURE(right);
            CHECK(ReadList(right).WrongNames.empty());
        }
    }

    TEST_CASE("The talk goes to another part, comes back, or ends") {
        const ReadList read("- { Say: Hi, JumpTo: Shop }\n- Visit: { Dialogue: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23, Part: Chat }\n- End: true\n");
        CHECK(read.Mistakes.empty());
        REQUIRE(read.Steps.size() == 3);
        CHECK(read.Steps[0].JumpTo->Part == "Shop");
        CHECK_FALSE(read.Steps[0].JumpTo->Dialogue.IsValid());
        CHECK_FALSE(read.Steps[0].Ends);
        CHECK(read.Steps[1].Visit->Part == "Chat");
        CHECK(read.Steps[1].Visit->Dialogue.ToString() == "7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23");
        CHECK(read.Steps[2].Ends);
    }

    TEST_CASE("A part that isn't there has its own line, and leaves nothing out") {
        const ReadList read("- Say: Hi\n  JumpTo: Shpo\n- Say: Ho\n  Visit: Strat\n");
        CHECK(read.Mistakes.empty());
        CHECK(read.Steps.size() == 2);
        REQUIRE(read.WrongNames.size() == 2);
        CHECK(read.WrongNames[0].Line == 2);
        CHECK(read.WrongNames[0].Problem == "there is no part Shpo, so the talk ends there. Did you mean Shop?");
        CHECK(read.WrongNames[1].Line == 4);
    }

    TEST_CASE("It is saved as it was written") {
        for (const char* step : { "{By: Smith, Say: Come in., Notes: {Code: 007, Mood: Angry}}","{Say: {ID: Welcome, Text: Come in.}}", "{Say: \"\"}", "{Say: \"~\"}", "{Say: \"!Go\"}", "{Say: \"{Gold}: a, b\"}", "{By: \"Null\", Say: Hi}",
                                  "{Say: \"Team #1\"}", "{Say: \"[a\"}", "{Say: \"One\\nTwo: 2\"}", "{Say: \"Who?\"}",
                                  "{Set: {PitStop: true, Job: Done, Code: !<tag:yaml.org,2002:str> 12, Lap: 2.0, Place: [1, 2]}}", "{Say: Hi, Add: {Gold: -20}}", "{Send: OpenShop, Values: {Page: 2}, Waits: true}",
                                  "{Say: Hi, JumpTo: Shop}", "{Visit: {Dialogue: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23, Part: Chat}}", "{End: true}", "{Say: Bye, Set: {PitStop: true}, End: true}", "{Answers: [{Say: Bye, End: true}, {Say: Hm, Visit: Shop, End: true}]}",
                                  "{Answers: [{Say: I come in., Set: {PitStop: true}, Then: [{By: Engineer, Say: Good.}, {End: true}]}, {Say: I stay out.}], JumpTo: Shop}",
                                  "{Name: Hint, If: {Gold: \">= 20\", PitStop: false}, Once: Playthrough, Set: {Hinted: true}}", "{By: Smith, Say: Hi, Seconds: 2.5}", "{Say: Hi, Seconds: 0.1}", "{Say: {ID: Laps, Values: {Lap: 3, Track: {ID: Oval}}}}", "{If: [{Gold: 3}, {IsFriend: true}], Then: [{Say: Hi}], Else: [{Say: Ho}]}",
                                  "{Answers: [{If: {Gold: 20}, Once: ThisTalk, Say: Fix it., Reason: You need 20 coins.}], Seconds: 5}" })
            CheckIsKept(step);
    }

    TEST_CASE("One with a mistake is left out as a whole, and the others are kept") {
        CheckIsLeftOut("Hello", "it isn't a map such as { Say: Hello }");
        CheckIsLeftOut("!Not { Say: Hi }", "it isn't a map such as { Say: Hello }");
        CheckIsLeftOut("{}", "it does nothing. It needs a word such as Say, Set or JumpTo");
        CheckIsLeftOut("{ Notes: { Mood: Angry } }", "it does nothing");
        CheckIsLeftOut("{ By: Smith, Set: { A: 1 } }", "By needs Say");
        CheckIsLeftOut("{ say: Hi }", "say isn't known in it. Did you mean Say?");
        CheckIsLeftOut("{ Say: Hi, Say: Ho }", "Say is in it twice");
        CheckIsLeftOut("{ Say: }", "Say has no value");
        CheckIsLeftOut("{ Say: [a] }", "a text is its words");
        CheckIsLeftOut("{ By: [a], Say: Hi }", "By needs a word");
        CheckIsLeftOut("{ Say: Hi, Notes: Angry }", "Notes are a map of words");
        CheckIsLeftOut("{ Say: Hi, Notes: { Mood: [a] } }", "Notes are a map of words");
        CheckIsLeftOut("{ Say: Hi, Notes: { Mood: A, Mood: B } }", "Mood is in it twice");
    }

    TEST_CASE("An effect with a mistake leaves its step out") {
        CheckIsLeftOut("{ Say: Hi, Sendd: OpenShop }", "Sendd isn't known in it. Did you mean Send?");
        CheckIsLeftOut("{ Set: PitStop }", "Set needs names and values, such as { Gold: 20 }");
        CheckIsLeftOut("{ Set: {} }", "Set needs names and values");
        CheckIsLeftOut("{ Set: { PitStop: } }", "PitStop has no value");
        CheckIsLeftOut("{ Set: { Job: [Open, Done] } }", "Job has no value");
        CheckIsLeftOut("{ Set: { Gold: 1, Gold: 2 } }", "Gold is in it twice");
        CheckIsLeftOut("{ Set: { !Not PitStop: true } }", "PitStop needs quotes");
        CheckIsLeftOut("{ Add: { Gold: many } }", "Gold can only be added to with a number");
        CheckIsLeftOut("{ Send: [a] }", "Send needs a word");
        CheckIsLeftOut("{ Set: { A: 1 }, Values: { Page: 2 } }", "Values needs Send");
        CheckIsLeftOut("{ Set: { A: 1 }, Waits: true }", "Waits needs Send");
        CheckIsLeftOut("{ Send: A, Waits: maybe }", "Waits is true or false");
    }

    TEST_CASE("A way with a mistake leaves its step out") {
        CheckIsLeftOut("{ JumpTo: [a] }", "JumpTo needs a word");
        CheckIsLeftOut("{ JumpTo: { Dialogue: Smith, Part: Shop } }", "JumpTo needs the name of a part, or { Dialogue: <its ID>, Part: Shop }");
        CheckIsLeftOut("{ Visit: { Dialogue: 7d2f9c1e-3b54-4a86-9e0d-5c1b8a7f6e23 } }", "Visit needs the name of a part");
        CheckIsLeftOut("{ JumpTo: Start, Visit: Start }", "nothing comes back from JumpTo");
        CheckIsLeftOut("{ Say: Bye, JumpTo: Start, End: true }", "nothing comes back from JumpTo, so what comes after it can't stand beside it: End");
        CheckIsLeftOut("{ End: false }", "End can't be false");
        CheckIsLeftOut("{ End: maybe }", "End is true or false");
    }

    TEST_CASE("A mistake inside the words of a text is found too") {
        CheckIsLeftOut("{ Say: { ID: Welcome, Text: !Go away } }", "Text needs quotes");
        CheckIsLeftOut("{ Say: { ID: Welcome, ID: Bye } }", "ID is in it twice");
        CheckIsLeftOut("{ Say: { ID: } }", "ID has no value");
        CheckIsLeftOut("{ Say: { ID: Welcome, Txt: Hi } }", "Txt isn't known in it. Did you mean Text?");
        CheckIsLeftOut("{ Say: { ID: Laps, Values: { Lap: 3, Lap: 4 } } }", "Lap is in it twice");
        CheckIsLeftOut("{ Say: { ID: Laps, Values: { Lap: !Not 3 } } }", "Lap needs quotes");
        CheckIsLeftOut("{ Say: { ID: Laps, Values: { !Not Lap: 3 } } }", "Lap needs quotes");
        CheckIsLeftOut("{ Say: { ID: Laps, Values: { Lap: } } }", "Lap has no value");
        CheckIsLeftOut("{ Say: { ID: Laps, Values: { Track: { ID: Oval, Values: { Lap: 3, Lap: 4 } } } } }", "Lap is in it twice");
        CheckIsLeftOut("{ Say: &say { ID: Laps, Values: { Track: *say } } }", "it stands in itself");
    }

    TEST_CASE("The line is that of the mistake, not that of the step") {
        CheckMistake("- By: Smith\n  Sya: Hi\n", 2, "a step is left out, because Sya isn't known in it");
        CheckMistake("- By: Smith\n  Say: Hi\n  Say: Ho\n", 3, "a step is left out, because Say is in it twice");
        CheckMistake("- By: Smith\n  Say:\n    ID: Welcome\n    Text: !Go away\n", 4, "a step is left out, because Text needs quotes");
        CheckMistake("- Add:\n    Gold: 5\n    Lap: many\n", 3, "a step is left out, because Lap can only be added to with a number");
        CheckMistake("- Set:\n    Gold: 5\n    Lap: [a, b]\n", 3, "a step is left out, because Lap has no value");
        CheckMistake("- Say: Hi\n  Waits: true\n", 2, "a step is left out, because Waits needs Send");
    }

    TEST_CASE("Words that need quotes are named") {
        CheckIsLeftOut("{ Set: { Job: !Open } }", "Job needs quotes");
        CheckIsLeftOut("{ Say: Yes, please. }", "please. isn't known in it. Words with a comma in them need quotes around them");
        CheckIsLeftOut("{ Say: !Go away }", "Say needs quotes around words that begin with ! or {");
        CheckIsLeftOut("{ Say: {Gold} }", "Say needs quotes around words that begin with ! or {");
    }
}
