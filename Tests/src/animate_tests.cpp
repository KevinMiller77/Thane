#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include <Core/AppFrame.h>
#include <Motion/TimedCalls.h>

#include "error_log.h"

using namespace Thane;

namespace {
    struct Stage {
        TimeHandle Animate(AnimateOptions options) {
            options.OnDone = [this] { Done++; };
            return Calls.Animate([this](float part) { Parts.push_back(part); }, options);
        }

        std::vector<float> RunFrame(float seconds) {
            Parts.clear();
            Calls.Update(seconds, seconds);

            return Parts;
        }

        std::vector<float> Parts;
        int Done = 0;
        TimedCalls Calls;
    };

    using Values = std::vector<float>;

    template<typename Options>
    concept CanLeaveOutSeconds = requires { Options { .Delay = 1.0f }; };
}

TEST_SUITE("Animate") {
    TEST_CASE("It gives the part of the time once a frame, ends at exactly 1, and OnDone comes once") {
        Stage stage;
        const TimeHandle change = stage.Animate({ .Seconds = 1.0f });
        CHECK(stage.Parts.empty());
        CHECK(stage.RunFrame(0.25f) == Values { 0.25f });
        CHECK(change.GetProgress() == 0.25f);
        CHECK(change.GetSecondsLeft() == 0.75f);
        CHECK(stage.RunFrame(0.5f) == Values { 0.75f });
        CHECK(stage.Done == 0);

        CHECK(stage.RunFrame(0.7f) == Values { 1.0f });
        CHECK(stage.Done == 1);
        CHECK_FALSE(change.IsRunning());
        CHECK(change.GetProgress() == 1.0f);
        CHECK(change.GetSecondsLeft() == 0.0f);
        CHECK(stage.RunFrame(1.0f).empty());
        CHECK(stage.Done == 1);
    }

    TEST_CASE("The easing shapes it") {
        Stage stage;
        stage.Animate({ .Seconds = 1.0f, .Ease = Ease::InQuad });
        CHECK(stage.RunFrame(0.5f) == Values { 0.25f });
        CHECK(stage.RunFrame(0.5f) == Values { 1.0f });
    }

    TEST_CASE("With a delay it isn't called before, and the rest of that frame counts") {
        Stage stage;
        const TimeHandle change = stage.Animate({ .Seconds = 1.0f, .Delay = 1.0f });
        CHECK(stage.RunFrame(0.5f).empty());
        CHECK(change.GetProgress() == 0.25f);
        CHECK(change.GetSecondsLeft() == 1.5f);
        CHECK(stage.RunFrame(0.75f) == Values { 0.25f });
        CHECK(stage.RunFrame(0.75f) == Values { 1.0f });
    }

    TEST_CASE("Several times it starts again, or goes back every second time, each time with the easing") {
        Stage stage;

        SUBCASE("Again") {
            stage.Animate({ .Seconds = 1.0f, .Ease = Ease::InQuad, .Times = 2 });
            CHECK(stage.RunFrame(0.5f) == Values { 0.25f });
            CHECK(stage.RunFrame(1.0f) == Values { 0.25f });
            CHECK(stage.RunFrame(1.0f) == Values { 1.0f });
        }

        SUBCASE("There and back") {
            stage.Animate({ .Seconds = 1.0f, .Ease = Ease::InQuad, .Times = 2, .GoesBack = true });
            CHECK(stage.RunFrame(0.5f) == Values { 0.25f });
            CHECK(stage.RunFrame(1.0f) == Values { 0.75f });
            CHECK(stage.RunFrame(1.0f) == Values { 0.0f });
        }

        CHECK(stage.Done == 1);
    }

    TEST_CASE("Forever it goes on, and finished it stays where it is") {
        Stage stage;
        TimeHandle change = stage.Animate({ .Seconds = 1.0f, .Times = Forever, .GoesBack = true });
        CHECK(stage.RunFrame(100.25f) == Values { 0.25f });
        CHECK(stage.RunFrame(1.0f) == Values { 0.75f });
        CHECK(change.GetProgress() == 0.25f);
        CHECK(std::isinf(change.GetSecondsLeft()));

        stage.Parts.clear();
        change.Finish();
        CHECK(stage.Parts.empty());
        CHECK(stage.Done == 1);
        CHECK_FALSE(change.IsRunning());
    }

    TEST_CASE("Finished it has the last value and OnDone now, also in its delay, and stopped it has neither") {
        Stage stage;
        TimeHandle change = stage.Animate({ .Seconds = 1.0f, .Delay = 1.0f });

        SUBCASE("Finished") {
            change.Finish();
            CHECK(stage.Parts == Values { 1.0f });
            CHECK(stage.Done == 1);
        }

        SUBCASE("Stopped") {
            change.Stop();
            CHECK(stage.Done == 0);
        }

        CHECK(stage.RunFrame(3.0f).empty());
    }

    TEST_CASE("Stopped by its own function it is over, also at the last value") {
        TimedCalls calls;
        TimeHandle change;
        int done = 0;
        change = calls.Animate([&](float) { change.Stop(); }, { .Seconds = 1.0f, .OnDone = [&] { done++; } });
        calls.Update(1.0f, 1.0f);
        CHECK_FALSE(change.IsRunning());
        CHECK(done == 0);
    }

    TEST_CASE("Finished by its own function or by OnDone, the end comes only once") {
        TimedCalls calls;
        TimeHandle change;
        std::vector<float> parts;
        int done = 0;
        bool isInOnDone = false;
        SUBCASE("Its function, on the way and at the last value") {}
        SUBCASE("OnDone") { isInOnDone = true; }

        change = calls.Animate(
            [&](float part) {
                parts.push_back(part);
                if (!isInOnDone)
                    change.Finish();
            },
            { .Seconds = 1.0f, .OnDone = [&] {
                done++;
                change.Finish();
            } });
        calls.Update(0.5f, 0.5f);
        calls.Update(1.0f, 1.0f);
        CHECK(parts == Values { 0.5f, 1.0f });
        CHECK(done == 1);
        CHECK_FALSE(change.IsRunning());
    }

    TEST_CASE("0 seconds give the last value in the next update, never at once") {
        Stage stage;
        stage.Animate({ .Seconds = 0.0f });
        CHECK(stage.Parts.empty());
        CHECK(stage.RunFrame(0.0f) == Values { 1.0f });
        CHECK(stage.Done == 1);
    }

    TEST_CASE("Timers and changes run in the order they are due, and at the same time in the order they were started") {
        TimedCalls calls;
        std::string heard;
        calls.Animate([&](float) { heard += 'a'; }, { .Seconds = 2.0f });
        calls.After(1.0f, [&] { heard += 'b'; });
        calls.Animate([&](float) { heard += 'c'; }, { .Seconds = 0.5f, .OnDone = [&] { heard += 'd'; } });
        calls.After(0.75f, [&] { heard += 'e'; });
        calls.Update(1.0f, 1.0f);
        CHECK(heard == "cdeab");
    }

    TEST_CASE("Started while a frame runs it doesn't count that one, and with the app's time it goes on in a pause") {
        Stage stage;

        SUBCASE("In a frame") {
            {
                const AppFrame frame;
                stage.Animate({ .Seconds = 1.0f });
                CHECK(stage.RunFrame(0.5f).empty());
            }

            CHECK(stage.RunFrame(0.5f) == Values { 0.5f });
        }

        SUBCASE("In a pause") {
            stage.Animate({ .Seconds = 1.0f });
            stage.Animate({ .Seconds = 1.0f, .UsesAppTime = true });
            stage.Calls.UpdateInPause(0.5f);
            CHECK(stage.Parts == Values { 0.5f });
        }
    }

    TEST_CASE("Once it is over, a kept handle doesn't keep what its functions have captured") {
        TimedCalls calls;
        Ref<int> treasure = CreateRef<int>(1);
        const std::weak_ptr<int> captured = treasure;
        TimeHandle change = calls.Animate([treasure](float) {}, { .Seconds = 1.0f, .OnDone = [treasure] {} });
        treasure = nullptr;
        CHECK_FALSE(captured.expired());

        SUBCASE("Done") { calls.Update(1.0f, 1.0f); }
        SUBCASE("Finished") { change.Finish(); }
        SUBCASE("All are stopped") { calls.StopAll(); }

        CHECK(captured.expired());
    }

    TEST_CASE("Without Seconds it doesn't compile, and what can't be is an error") {
        CHECK_FALSE(CanLeaveOutSeconds<AnimateOptions>);

        Stage stage;
        ErrorLog errors;
        SUBCASE("A negative time is taken as 0") {
            stage.Animate({ .Seconds = -1.0f });
            CHECK(stage.RunFrame(0.0f) == Values { 1.0f });
        }

        SUBCASE("A negative delay is taken as 0") {
            stage.Animate({ .Seconds = 1.0f, .Delay = -1.0f });
            CHECK(stage.RunFrame(0.25f) == Values { 0.25f });
        }

        SUBCASE("Not a number") { CHECK_FALSE(stage.Animate({ .Seconds = std::numeric_limits<float>::quiet_NaN() }).IsRunning()); }
        SUBCASE("Never") { CHECK_FALSE(stage.Animate({ .Seconds = 1.0f, .Times = 0 }).IsRunning()); }
        SUBCASE("0 seconds forever") { CHECK_FALSE(stage.Animate({ .Seconds = 0.0f, .Times = Forever }).IsRunning()); }
        SUBCASE("No function") { CHECK_FALSE(stage.Calls.Animate(nullptr, { .Seconds = 1.0f }).IsRunning()); }

        CHECK(errors.Errors.size() == 1);
    }
}
