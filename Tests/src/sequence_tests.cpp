#include <doctest/doctest.h>

#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include <Debugging/DebugVariables.h>
#include <Motion/TimedCalls.h>
#include <Utils/Logging.h>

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
}
