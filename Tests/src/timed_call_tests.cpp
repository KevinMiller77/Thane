#include <doctest/doctest.h>

#include <functional>
#include <limits>
#include <memory>
#include <string>

#include <Motion/TimedCalls.h>

#include "error_log.h"

using namespace Thane;

namespace {
    struct Clock {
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

TEST_SUITE("Timed calls") {
    TEST_CASE("After calls once, when the time is over") {
        Clock clock;
        const TimeHandle wait = clock.Calls.After(1.0f, clock.Note('a'));
        CHECK(clock.RunFrame(0.75f).empty());
        CHECK(wait.IsRunning());
        CHECK(wait.GetProgress() == 0.75f);
        CHECK(wait.GetSecondsLeft() == 0.25f);

        CHECK(clock.RunFrame(0.25f) == "a");
        CHECK_FALSE(wait.IsRunning());
        CHECK(wait.GetProgress() == 1.0f);
        CHECK(wait.GetSecondsLeft() == 0.0f);
        CHECK(clock.RunFrame(5.0f).empty());
    }

    TEST_CASE("After 0 seconds it calls in the next update, never at once") {
        Clock clock;
        clock.Calls.After(0.0f, clock.Note('a'));
        CHECK(clock.Heard.empty());
        CHECK(clock.RunFrame(0.0f) == "a");
    }

    TEST_CASE("In a long frame the earlier one is called first, and at the same time the one that was started first") {
        Clock clock;
        clock.Calls.After(0.75f, clock.Note('c'));
        clock.Calls.After(0.5f, clock.Note('a'));
        clock.Calls.After(0.5f, clock.Note('b'));
        clock.Calls.After(0.0f, clock.Note('0'));
        CHECK(clock.RunFrame(2.0f) == "0abc");
    }

    TEST_CASE("One that is started by another is called in the next frame at the earliest") {
        Clock clock;
        clock.Calls.After(0.5f, [&] {
            clock.Heard += 'a';
            clock.Calls.After(0.0f, clock.Note('b'));
        });
        CHECK(clock.RunFrame(10.0f) == "a");
        CHECK(clock.RunFrame(0.0f) == "b");
    }

    TEST_CASE("Its own function can use the handle, and stop another one that is due in the same frame") {
        Clock clock;
        TimeHandle own, other;
        own = clock.Calls.After(0.5f, [&] {
            clock.Heard += 'a';
            other.Stop();
            CHECK(own.IsRunning());

            SUBCASE("Stopped") { own.Stop(); }
            SUBCASE("Finished") { own.Finish(); }
            SUBCASE("Replaced") { own = clock.Calls.After(1.0f, clock.Note('n')); }
            clock.Heard += '.';
        });
        other = clock.Calls.After(0.75f, clock.Note('b'));
        CHECK(clock.RunFrame(1.0f) == "a.");
        clock.RunFrame(1.0f);
        CHECK_FALSE(own.IsRunning());
    }

    TEST_CASE("Stopped it isn't called, and finished it is called now") {
        Clock clock;
        TimeHandle stopped = clock.Calls.After(1.0f, clock.Note('a'));
        TimeHandle finished = clock.Calls.After(1.0f, clock.Note('b'));
        stopped.Stop();
        finished.Finish();
        CHECK(clock.Heard == "b");
        CHECK(finished.GetProgress() == 1.0f);
        CHECK(clock.RunFrame(2.0f).empty());
    }

    TEST_CASE("Once it is over, a kept handle doesn't keep what the function has captured") {
        TimeHandle wait;
        auto clock = CreateScope<Clock>();
        Ref<int> treasure = CreateRef<int>(1);
        const std::weak_ptr<int> captured = treasure;
        wait = clock->Calls.After(1.0f, [treasure] {});
        treasure = nullptr;
        CHECK_FALSE(captured.expired());

        SUBCASE("Called") { clock->RunFrame(1.0f); }
        SUBCASE("Finished") { wait.Finish(); }
        SUBCASE("Stopped") {
            wait.Stop();
            clock->RunFrame(0.0f);
        }
        SUBCASE("All are stopped") { clock->Calls.StopAll(); }
        SUBCASE("The owner is gone") { clock = nullptr; }

        CHECK(captured.expired());
        CHECK_FALSE(wait.IsRunning());
    }

    TEST_CASE("After an hour of short frames it is still called in the right one") {
        Clock clock;
        clock.Calls.After(3600.0f, clock.Note('a'));
        constexpr int frames = 3600 * 60;
        for (int i = 0; i < frames - 1; i++)
            clock.RunFrame(1.0f / 60.0f);

        CHECK(clock.Heard.empty());
        CHECK(clock.RunFrame(1.0f / 60.0f) == "a");
    }

    TEST_CASE("With the app's time it goes on in slow motion and in a pause") {
        Clock clock;
        clock.Calls.After(0.5f, clock.Note('s'));
        clock.Calls.After(1.0f, clock.Note('a'), { .UsesAppTime = true });
        clock.Calls.After(0.0f, clock.Note('0'));

        SUBCASE("Slow, the order is that of the frame") {
            clock.Calls.Update(0.5f, 2.0f);
            CHECK(clock.Heard == "0as");
        }

        SUBCASE("Paused, the others stand still, also one after 0 seconds") {
            clock.Calls.UpdateInPause(2.0f);
            CHECK(clock.Heard == "a");
            clock.Calls.Update(0.5f, 0.5f);
            CHECK(clock.Heard == "a0s");
        }
    }

    TEST_CASE("A negative time is an error and taken as 0, and one that isn't a number or has no function is refused") {
        Clock clock;
        ErrorLog errors;
        clock.Calls.After(-1.0f, clock.Note('a'));
        CHECK(errors.Errors.size() == 1);
        CHECK(clock.RunFrame(0.0f) == "a");

        for (float seconds : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() }) {
            errors.Errors.clear();
            CHECK_FALSE(clock.Calls.After(seconds, clock.Note('a')).IsRunning());
            CHECK(errors.Errors.size() == 1);
        }

        CHECK_FALSE(clock.Calls.After(1.0f, nullptr).IsRunning());
        CHECK(errors.Errors.size() == 2);
    }
}
