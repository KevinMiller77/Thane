#include <doctest/doctest.h>

#include <cmath>
#include <limits>

#include <Motion/SpeedChanges.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    float RunFrame(SpeedChanges& changes, float ts) {
        const float speed = changes.BeginFrame();
        changes.EndFrame(ts);

        return speed;
    }
}

TEST_SUITE("Speed changes") {
    TEST_CASE("Two at once are multiplied, and each ends by itself") {
        SpeedChanges changes;
        CHECK(changes.GetSpeed() == 1.0f);

        TimeHandle slow = changes.Add(0.5f, {});
        changes.Add(0.5f, { .Seconds = 1.0f });
        CHECK(RunFrame(changes, 0.5f) == 0.25f);
        CHECK(RunFrame(changes, 0.5f) == 0.25f);
        CHECK(RunFrame(changes, 0.5f) == 0.5f);

        changes.Add(0.0f, { .Seconds = 0.5f });
        CHECK(RunFrame(changes, 0.5f) == 0.0f);
        CHECK(RunFrame(changes, 0.5f) == 0.5f);

        slow.Stop();
        CHECK(changes.GetSpeed() == 1.0f);
    }

    TEST_CASE("It eases there and back within its seconds") {
        SpeedChanges changes;
        changes.Add(0.0f, { .Seconds = 4.0f, .EaseIn = 1.0f, .EaseOut = 2.0f });
        CHECK(RunFrame(changes, 0.5f) == 1.0f);
        CHECK(RunFrame(changes, 0.5f) == 0.5f);
        CHECK(RunFrame(changes, 1.0f) == 0.0f);
        CHECK(RunFrame(changes, 1.0f) == 0.0f);
        CHECK(RunFrame(changes, 1.0f) == 0.5f);
        CHECK(RunFrame(changes, 1.0f) == 1.0f);
    }

    TEST_CASE("Ways that are longer than the seconds get shorter together") {
        SpeedChanges changes;
        changes.Add(3.0f, { .Seconds = 2.0f, .EaseIn = 3.0f, .EaseOut = 1.0f });
        CHECK(RunFrame(changes, 0.75f) == 1.0f);
        CHECK(RunFrame(changes, 0.75f) == 2.0f);
        CHECK(RunFrame(changes, 0.25f) == 3.0f);
        CHECK(RunFrame(changes, 0.25f) == 2.0f);
        CHECK(RunFrame(changes, 0.25f) == 1.0f);
    }

    TEST_CASE("Without an end it still eases in, and then is exactly as fast as the game said") {
        SpeedChanges changes;
        changes.Add(0.1f, { .EaseIn = 1.0f });
        CHECK(RunFrame(changes, 0.5f) == 1.0f);
        CHECK(RunFrame(changes, 0.5f) == doctest::Approx(0.55f));
        CHECK(RunFrame(changes, 1.0f) == 0.1f);
    }

    TEST_CASE("Two can end in the same frame") {
        SpeedChanges changes;
        const TimeHandle first = changes.Add(0.5f, { .Seconds = 1.0f }), second = changes.Add(0.5f, { .Seconds = 1.0f });
        const TimeHandle third = changes.Add(0.5f, { .Seconds = 2.0f });
        CHECK(RunFrame(changes, 1.0f) == 0.125f);
        CHECK_FALSE(first.IsRunning());
        CHECK_FALSE(second.IsRunning());
        CHECK(third.GetSecondsLeft() == 1.0f);
        CHECK(RunFrame(changes, 1.0f) == 0.5f);
        CHECK(changes.GetSpeed() == 1.0f);
    }

    TEST_CASE("Stopped in the middle of a frame, it stays where it was") {
        SpeedChanges changes;
        TimeHandle handle = changes.Add(0.5f, { .Seconds = 4.0f });
        RunFrame(changes, 1.0f);

        changes.BeginFrame();
        handle.Stop();
        changes.EndFrame(1.0f);
        CHECK(handle.GetProgress() == 0.25f);
    }

    TEST_CASE("One that begins in the middle of a frame counts from the next one") {
        SpeedChanges changes;
        changes.BeginFrame();
        TimeHandle freeze = changes.Add(0.0f, { .Seconds = 0.5f });
        changes.EndFrame(10.0f);
        CHECK(freeze.GetSecondsLeft() == 0.5f);
        CHECK(RunFrame(changes, 0.5f) == 0.0f);
        CHECK_FALSE(freeze.IsRunning());
    }

    TEST_CASE("Finished by the game or by a frame that is too long, it is at its end") {
        SpeedChanges changes;
        TimeHandle handle = changes.Add(0.5f, { .Seconds = 4.0f });
        RunFrame(changes, 1.0f);
        CHECK(handle.GetProgress() == 0.25f);

        SUBCASE("By the game") { handle.Finish(); }
        SUBCASE("By a long frame") { RunFrame(changes, 100.0f); }

        CHECK_FALSE(handle.IsRunning());
        CHECK(handle.GetProgress() == 1.0f);
        CHECK(changes.GetSpeed() == 1.0f);
    }

    TEST_CASE("Without seconds it has no end, and its handle can be thrown away") {
        SpeedChanges changes;
        const TimeHandle handle = changes.Add(0.5f, {});
        for (int i = 0; i < 100; i++)
            CHECK(RunFrame(changes, 100.0f) == 0.5f);

        CHECK(handle.GetProgress() == 0.0f);
        CHECK(handle.GetSecondsLeft() == std::numeric_limits<float>::infinity());
    }

    TEST_CASE("It ends with whoever counts it") {
        TimeHandle handle;
        {
            SpeedChanges changes;
            handle = changes.Add(0.5f, {});
            CHECK(handle.IsRunning());
        }

        CHECK_FALSE(handle.IsRunning());
    }

    TEST_CASE("Time doesn't run backwards, and a negative time is 0") {
        SpeedChanges changes;
        ErrorLog errors;
        for (float speed : { -0.5f, std::nanf(""), std::numeric_limits<float>::infinity() })
            CHECK_FALSE(changes.Add(speed, {}).IsRunning());
        CHECK(errors.Errors.size() == 3);
        CHECK(changes.GetSpeed() == 1.0f);

        CHECK_FALSE(changes.Add(0.5f, { .Seconds = -1.0f }).IsRunning());
        changes.Add(0.5f, { .Seconds = 1.0f, .EaseIn = -1.0f, .EaseOut = -1.0f });
        CHECK(errors.Errors.size() == 6);
        CHECK(RunFrame(changes, 0.5f) == 0.5f);
    }

    TEST_CASE("A time that is no number or has no end is refused") {
        SpeedChanges changes;
        ErrorLog errors;
        const float infinite = std::numeric_limits<float>::infinity();
        CHECK_FALSE(changes.Add(0.5f, { .Seconds = infinite }).IsRunning());
        CHECK_FALSE(changes.Add(0.5f, { .Seconds = std::nanf("") }).IsRunning());
        CHECK_FALSE(changes.Add(0.5f, { .EaseIn = infinite }).IsRunning());
        CHECK_FALSE(changes.Add(0.5f, { .Seconds = 1.0f, .EaseOut = infinite }).IsRunning());

        REQUIRE(errors.Errors.size() == 4);
        CHECK(errors.Errors[0].find("Seconds of a ChangeSpeed is inf") != std::string::npos);
        CHECK(errors.Errors[3].find("EaseOut of a ChangeSpeed is inf") != std::string::npos);
        CHECK(changes.GetSpeed() == 1.0f);
    }

    TEST_CASE("Easing out without an end is a warning") {
        SpeedChanges changes;
        WarningLog warnings;
        changes.Add(0.5f, { .EaseOut = 1.0f });
        CHECK(warnings.Warnings.size() == 1);
        CHECK(RunFrame(changes, 1.0f) == 0.5f);
    }
}
