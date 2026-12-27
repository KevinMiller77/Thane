#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Motion/TimedCalls.h>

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
}

TEST_SUITE("Sequence") {
    TEST_CASE("Its steps come one after the other, from the next update on, and then it is over") {
        Play play;
        const Sequence intro = play.Calls.StartSequence().Do(play.Note('a')).Do(play.Note('b'));
        CHECK(play.Heard.empty());
        CHECK(intro.GetStep() == 1);
        CHECK(intro.GetProgress() == 0.0f);

        CHECK(play.RunFrame(0.25f) == "ab");
        CHECK_FALSE(intro.IsRunning());
        CHECK(intro.GetStep() == 0);
        CHECK(intro.GetProgress() == 1.0f);
        CHECK(play.RunFrame(5.0f).empty());
    }
}
