#include <doctest/doctest.h>

#include <string>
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

        explicit ReadList(const std::string& text) {
            DialogueChecker checker;
            Steps = ReadSteps(YAML::Load(text));
            checker.LeaveOutMistakes(Steps);
            Mistakes = checker.GetMistakes();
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

    TEST_CASE("It is saved as it was written") {
        for (const char* step : { "{By: Smith, Say: Come in., Notes: {Code: 007, Mood: Angry}}","{Say: {ID: Welcome, Text: Come in.}}", "{Say: \"\"}", "{Say: \"~\"}", "{Say: \"!Go\"}", "{Say: \"{Gold}: a, b\"}", "{By: \"Null\", Say: Hi}",
                                  "{Say: \"Team #1\"}", "{Say: \"[a\"}", "{Say: \"One\\nTwo: 2\"}", "{Say: \"Who?\"}" })
            CheckIsKept(step);
    }

    TEST_CASE("One with a mistake is left out as a whole, and the others are kept") {
        CheckIsLeftOut("Hello", "it isn't a map such as { Say: Hello }");
        CheckIsLeftOut("!Not { Say: Hi }", "it isn't a map such as { Say: Hello }");
        CheckIsLeftOut("{ By: Smith }", "it needs a Say");
        CheckIsLeftOut("{ say: Hi }", "say isn't known in it. Did you mean Say?");
        CheckIsLeftOut("{ Say: Hi, Say: Ho }", "Say is in it twice");
        CheckIsLeftOut("{ Say: }", "Say has no value");
        CheckIsLeftOut("{ Say: [a] }", "a text is its words");
        CheckIsLeftOut("{ By: [a], Say: Hi }", "By needs a word");
        CheckIsLeftOut("{ Say: Hi, Notes: Angry }", "Notes are a map of words");
        CheckIsLeftOut("{ Say: Hi, Notes: { Mood: [a] } }", "Notes are a map of words");
        CheckIsLeftOut("{ Say: Hi, Notes: { Mood: A, Mood: B } }", "Mood is in it twice");
    }

    TEST_CASE("A mistake inside the words of a text is found too") {
        CheckIsLeftOut("{ Say: { ID: Welcome, Text: !Go away } }", "Text needs quotes");
        CheckIsLeftOut("{ Say: { ID: Welcome, ID: Bye } }", "ID is in it twice");
        CheckIsLeftOut("{ Say: { ID: } }", "ID has no value");
        CheckIsLeftOut("{ Say: { ID: Welcome, Txt: Hi } }", "Txt isn't known in it. Did you mean Text?");
    }

    TEST_CASE("The line is that of the mistake, not that of the step") {
        CheckMistake("- By: Smith\n  Sya: Hi\n", 2, "a step is left out, because Sya isn't known in it");
        CheckMistake("- By: Smith\n  Say: Hi\n  Say: Ho\n", 3, "a step is left out, because Say is in it twice");
        CheckMistake("- By: Smith\n  Say:\n    ID: Welcome\n    Text: !Go away\n", 4, "a step is left out, because Text needs quotes");
    }

    TEST_CASE("Words that need quotes are named") {
        CheckIsLeftOut("{ Say: Yes, please. }", "please. isn't known in it. Words with a comma in them need quotes around them");
        CheckIsLeftOut("{ Say: !Go away }", "Say needs quotes around words that begin with ! or {");
        CheckIsLeftOut("{ Say: {Gold} }", "Say needs quotes around words that begin with ! or {");
    }
}
