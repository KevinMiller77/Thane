#include <doctest/doctest.h>

#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include <Debugging/DebugVariables.h>
#include <Motion/TimedCalls.h>
#include <Utils/Logging.h>

#include "error_log.h"

using namespace Thane;

namespace {
    struct Play {
        std::function<void()> Note(char letter) {
            return [this, letter] { Heard += letter; };
        }

        std::string RunFrame(float seconds) {
            Heard.clear();
            Calls.Update(seconds, seconds);

            return Heard;
        }

        std::string Heard;
        TimedCalls Calls;
    };

    struct ShownSequences {
        ShownSequences() {
            Set("1");
            Sink = Log::AddSink([this](LogLevel level, const char* text) { Texts.push_back(text); }, false);
        }

        ~ShownSequences() {
            Log::RemoveSink(Sink);
            Set("0");
        }

        static void Set(const char* value) {
#ifdef _WIN32
            _putenv_s(DebugVariables::Sequences, value);
#else
            setenv(DebugVariables::Sequences, value, 1);
#endif
        }

        std::vector<std::string> Texts;
        uint32_t Sink = 0;
    };
}

TEST_SUITE("Sequence") {
    TEST_CASE("Switched on, the log says each step") {
        Play play;
        ShownSequences shown;
        play.Calls.StartSequence().Do(play.Note('a')).Wait(1.0f);
        play.RunFrame(0.5f);
        play.RunFrame(0.25f);
        REQUIRE(shown.Texts.size() == 2);
        CHECK(shown.Texts[0].find("is at step 1 of 2, Do") != std::string::npos);
        CHECK(shown.Texts[1].find("is at step 2 of 2, Wait") != std::string::npos);
    }

    TEST_CASE("Its steps come one after the other, from the next update on, and then it is over") {
        Play play;
        const Sequence intro = play.Calls.StartSequence().Do(play.Note('a')).Do(play.Note('b')).Wait(1.0f).Do(play.Note('c'));
        CHECK(play.Heard.empty());
        CHECK(intro.GetStep() == 1);

        CHECK(play.RunFrame(0.25f) == "ab");
        CHECK(intro.GetStep() == 3);
        CHECK(intro.GetProgress() == 0.5f);
        CHECK(intro.GetSecondsLeft() == 0.75f);
        CHECK(play.RunFrame(0.5f).empty());

        CHECK(play.RunFrame(0.25f) == "c");
        CHECK_FALSE(intro.IsRunning());
        CHECK(intro.GetStep() == 0);
        CHECK(intro.GetProgress() == 1.0f);
        CHECK(play.RunFrame(5.0f).empty());
    }

    TEST_CASE("In a long frame it goes on, and timers in between come in order") {
        Play play;
        play.Calls.StartSequence().Wait(0.25f).Do(play.Note('a')).Wait(0.5f).Do(play.Note('c')).Wait(1.0f).Do(play.Note('e'));
        play.Calls.After(0.5f, play.Note('b'));
        play.Calls.After(1.0f, play.Note('d'));
        CHECK(play.RunFrame(1.5f) == "abcd");
        CHECK(play.RunFrame(0.25f) == "e");
    }

    TEST_CASE("Until is asked once a frame, and what comes after it counts from there") {
        Play play;
        int asked = 0;
        bool hasArrived = false;
        play.Calls.StartSequence().Wait(0.5f).Until([&] { asked++; return hasArrived; }).Wait(1.0f).Do(play.Note('a'));
        play.RunFrame(1.0f);
        CHECK(asked == 1);
        play.RunFrame(1.0f);
        CHECK(asked == 2);
        hasArrived = true;
        play.RunFrame(1.0f);
        CHECK(asked == 3);
        CHECK(play.RunFrame(0.75f).empty());
        CHECK(play.RunFrame(0.25f) == "a");
        CHECK(asked == 3);
    }

    TEST_CASE("When Until is true at once, no time is lost") {
        Play play;
        play.Calls.StartSequence().Wait(0.25f).Until([] { return true; }).Wait(0.5f).Do(play.Note('a'));
        CHECK(play.RunFrame(0.75f) == "a");
    }

    TEST_CASE("While the scene stands still, Do and Until go on and Wait doesn't") {
        Play play;
        play.Calls.StartSequence().Do(play.Note('a')).Until([] { return true; }).Wait(0.0f).Do(play.Note('b')).Wait(0.5f).Do(play.Note('c'));
        CHECK(play.RunFrame(0.0f) == "ab");
        CHECK(play.RunFrame(0.0f).empty());
        CHECK(play.RunFrame(0.5f) == "c");
    }

    TEST_CASE("Finished, each Do that is left runs now, in order, and nothing is waited for") {
        Play play;
        bool wasAsked = false;
        Sequence intro = play.Calls.StartSequence().Do(play.Note('a')).Wait(5.0f).Do(play.Note('b')).Until([&] { wasAsked = true; return false; }).Do(play.Note('c'));

        SUBCASE("Before it began") {
            intro.Finish();
            CHECK(play.Heard == "abc");
        }

        SUBCASE("In the middle") {
            play.RunFrame(1.0f);
            play.Heard.clear();
            intro.Finish();
            CHECK(play.Heard == "bc");
        }

        CHECK_FALSE(wasAsked);
        CHECK_FALSE(intro.IsRunning());
        CHECK(play.RunFrame(10.0f).empty());
    }

    TEST_CASE("Stopped nothing more comes, also by one of its own steps") {
        Play play;
        Sequence intro;
        intro = play.Calls.StartSequence().Do(play.Note('a')).Do([&] { intro.Stop(); }).Do(play.Note('b'));

        SUBCASE("In an update") { play.RunFrame(1.0f); }
        SUBCASE("While it is finished") { intro.Finish(); }

        CHECK(play.Heard == "a");
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("A step can finish its own sequence, start it anew, or add one") {
        Play play;
        Sequence intro;

        SUBCASE("Finish") {
            intro = play.Calls.StartSequence().Do([&] { play.Heard += 'a'; intro.Finish(); }).Wait(5.0f).Do(play.Note('b'));
            CHECK(play.RunFrame(1.0f) == "ab");
            CHECK_FALSE(intro.IsRunning());
        }

        SUBCASE("Start anew") {
            intro = play.Calls.StartSequence().Do([&] { intro = play.Calls.StartSequence().Do(play.Note('b')); }).Do(play.Note('a'));
            CHECK(play.RunFrame(1.0f) == "a");
            CHECK(play.RunFrame(1.0f) == "b");
        }

        SUBCASE("Add") {
            intro = play.Calls.StartSequence().Do([&] { intro.Do(play.Note('b')); }).Do(play.Note('a'));
            CHECK(play.RunFrame(1.0f) == "ab");
        }
    }

    TEST_CASE("Once it is over, a kept handle doesn't keep what its functions have captured") {
        Play play;
        Ref<int> treasure = CreateRef<int>(1);
        const std::weak_ptr<int> captured = treasure;
        Sequence intro = play.Calls.StartSequence().Wait(1.0f).Do([treasure] {});
        treasure = nullptr;
        CHECK_FALSE(captured.expired());

        SUBCASE("Done") { play.RunFrame(1.0f); }
        SUBCASE("Finished") { intro.Finish(); }
        SUBCASE("All are stopped") { play.Calls.StopAll(); }

        CHECK(captured.expired());
    }

    TEST_CASE("With the app's time it goes on in a pause") {
        Play play;
        play.Calls.StartSequence().Wait(1.0f).Do(play.Note('s'));
        play.Calls.StartSequence({ .UsesAppTime = true }).Wait(1.0f).Do(play.Note('a'));
        play.Calls.UpdateInPause(1.0f);
        CHECK(play.Heard == "a");
    }

    TEST_CASE("What can't be a step is an error and left out, and so is one for a sequence that is over") {
        Play play;
        ErrorLog errors;
        Sequence intro = play.Calls.StartSequence().Do(nullptr).Until(nullptr).Wait(std::numeric_limits<float>::infinity()).Wait(-1.0f).Do(play.Note('a'));
        CHECK(errors.Errors.size() == 4);
        CHECK(play.RunFrame(0.0f) == "a");

        intro.Do(play.Note('b'));
        REQUIRE(errors.Errors.size() == 5);
        CHECK(errors.Errors[4].find("Do is added to a sequence that is over") != std::string::npos);
        CHECK(play.RunFrame(1.0f).empty());
    }
}
