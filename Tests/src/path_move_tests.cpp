#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <vector>

#include <Thane.h>

#include "yard.h"

using namespace Thane;

namespace {
    const std::vector<Vec3f> s_Corner = { { 0.0f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f }, { 2.0f, 2.0f, 0.0f } };
    const std::vector<Vec3f> s_Square = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };
    const std::vector<Vec3f> s_Line = { { 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } };
}

TEST_SUITE("Moves along a path") {
    TEST_CASE("It goes along at an even speed, round corners too, with a mover and without") {
        for (bool hasMover : { false, true }) {
            Yard yard;
            Entity piece = hasMover ? yard.AddMover({ 0.0f, 0.0f, 5.0f }) : yard.Add({ 0.0f, 0.0f, 5.0f });
            const TimeHandle move = yard.Area->MoveAlong(piece, Path(s_Corner), { .Speed = 2.0f, .OnDone = yard.CountDone() });
            yard.Run(7);
            CHECK(IsNear(GetPlace(piece), { 1.75f, 0.0f, 5.0f }));
            yard.Run(2);
            CHECK(IsNear(GetPlace(piece), { 2.0f, 0.25f, 5.0f }));
            CHECK(move.GetProgress() == doctest::Approx(2.25f / 4.0f));
            CHECK(move.GetSecondsLeft() == doctest::Approx(1.75f / 2.0f));

            yard.Run(6);
            CHECK(yard.Done == 0);
            yard.Run(1);
            CHECK(yard.Done == 1);
            CHECK(IsNear(GetPlace(piece), { 2.0f, 2.0f, 5.0f }));
            CHECK_FALSE(move.IsRunning());
        }
    }

    TEST_CASE("With Seconds it is there after them, eased, and begins on the path. An easing can go past the end") {
        Yard yard;
        Entity slow = yard.Add({ -9.0f, 3.0f, 0.0f }), swings = yard.Add({});
        yard.Area->MoveAlong(slow, Path(s_Line), { .Seconds = 1.0f, .Ease = Ease::InQuad, .OnDone = yard.CountDone() });
        yard.Area->MoveAlong(swings, Path(s_Line), { .Seconds = 1.0f, .Ease = Ease::OutBack });
        yard.Run(4);
        CHECK(IsNear(GetPlace(slow), { 1.0f, 0.0f, 0.0f }));
        CHECK(GetPlace(swings).X > 4.0f);
        yard.Run(3);
        CHECK(yard.Done == 0);
        yard.Run(1);
        CHECK(yard.Done == 1);
        CHECK(IsNear(GetPlace(slow), { 4.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(swings), { 4.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Who starts beside the end, or beside a path of one point, isn't thrown there") {
        for (bool isPoint : { true, false }) {
            Yard yard;
            Entity guard = yard.AddMover({ 7.0f, 0.0f, 0.0f });
            yard.Area->MoveAlong(guard, isPoint ? Path({ { 4.0f, 0.0f, 0.0f } }) : Path(s_Line), { .Speed = 2.0f, .Times = 2, .GoesBack = true, .StartsAt = 9.0f, .OnDone = yard.CountDone() });
            yard.Run(1);
            CHECK(IsNear(GetPlace(guard), { 6.75f, 0.0f, 0.0f }));
            yard.Run(11);
            CHECK(IsNear(GetPlace(guard), { 4.0f, 0.0f, 0.0f }));
            CHECK(yard.Done == (isPoint ? 1 : 0));
        }
    }

    TEST_CASE("Forever goes round a closed path, back and forth with GoesBack, and otherwise from the start again") {
        Yard yard;
        Entity racer = yard.Add({ 0.5f, 0.0f, 0.0f }), lift = yard.Add({}), cloud = yard.Add({ 2.0f, 0.0f, 0.0f });
        yard.Area->MoveAlong(racer, Path(s_Square, { .IsClosed = true }), { .Speed = 2.0f, .Times = Forever, .StartsAt = 0.5f });
        yard.Area->MoveAlong(lift, Path(s_Line), { .Speed = 2.0f, .Times = Forever, .GoesBack = true });
        const TimeHandle drifts = yard.Area->MoveAlong(cloud, Path(s_Line), { .Speed = 2.0f, .Times = Forever, .StartsAt = 2.0f });
        yard.Run(12);
        CHECK(IsNear(GetPlace(cloud), { 1.0f, 0.0f, 0.0f }));
        CHECK(std::isinf(drifts.GetSecondsLeft()));
        yard.Run(8);
        CHECK(IsNear(GetPlace(lift), { 3.0f, 0.0f, 0.0f }));
        yard.Run(18);
        CHECK(IsNear(GetPlace(racer), { 1.0f, 1.0f, 0.0f }));
    }
}
