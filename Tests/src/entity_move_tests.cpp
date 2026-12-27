#include <doctest/doctest.h>

#include <limits>

#include <Thane.h>

#include "error_log.h"
#include "yard.h"

using namespace Thane;

TEST_SUITE("Moves") {
    TEST_CASE("MoveTo goes straight there at its speed, and OnDone comes in the step that arrives") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 3.0f });
        const TimeHandle move = yard.Area->MoveTo(piece, { 3.0f, 4.0f, 3.0f }, { .Speed = 4.0f, .OnDone = yard.CountDone() });
        CHECK(GetPlace(piece) == Vec3f(0.0f, 0.0f, 3.0f));

        yard.Run(2);
        CHECK(IsNear(GetPlace(piece), { 0.6f, 0.8f, 3.0f }));
        CHECK(move.GetProgress() == doctest::Approx(0.2f));
        CHECK(move.GetSecondsLeft() == doctest::Approx(1.0f));

        yard.Run(7);
        CHECK(yard.Done == 0);
        yard.Run(1);
        CHECK(yard.Done == 1);
        CHECK(IsNear(GetPlace(piece), { 3.0f, 4.0f, 3.0f }));
        CHECK_FALSE(move.IsRunning());
        CHECK(move.GetProgress() == 1.0f);

        yard.Run(3);
        CHECK(yard.Done == 1);
    }

    TEST_CASE("Stopped it stays where it is, and Finish puts it there") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 0.0f });
        TimeHandle move = yard.Area->MoveTo(piece, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f, .OnDone = yard.CountDone() });
        yard.Run(1);

        SUBCASE("Stop") {
            move.Stop();
            yard.Run(2);
            CHECK(IsNear(GetPlace(piece), { 0.25f, 0.0f, 0.0f }));
            CHECK(yard.Done == 0);
        }

        SUBCASE("Finish") {
            move.Finish();
            CHECK(IsNear(GetPlace(piece), { 4.0f, 0.0f, 0.0f }));
            CHECK(yard.Done == 1);
        }
    }

    TEST_CASE("A new one takes over, without OnDone of the old one") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 0.0f });
        const TimeHandle first = yard.Area->MoveTo(piece, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f, .OnDone = yard.CountDone() });
        yard.Run(4);
        const TimeHandle second = yard.Area->MoveTo(piece, { 1.0f, 2.0f, 0.0f }, { .Speed = 2.0f });
        CHECK_FALSE(first.IsRunning());
        yard.Run(8);
        CHECK(IsNear(GetPlace(piece), { 1.0f, 2.0f, 0.0f }));
        CHECK_FALSE(second.IsRunning());
        CHECK(yard.Done == 0);
    }

    TEST_CASE("It ends when the entity or the scene is gone, and OnDone can remove the entity") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 0.0f });
        TimeHandle move = yard.Area->MoveTo(piece, { 0.25f, 0.0f, 0.0f }, { .Speed = 2.0f, .OnDone = [&] {
            yard.Done++;
            yard.Area->RemoveEntity(piece);
        } });

        SUBCASE("Entity") {
            yard.Area->RemoveEntity(piece);
            yard.Run(2);
            CHECK(yard.Done == 0);
        }

        SUBCASE("Scene") {
            yard.Area->OnStop();
            CHECK(yard.Done == 0);
        }

        SUBCASE("In OnDone") {
            yard.Run(2);
            CHECK(yard.Done == 1);
            CHECK_FALSE(piece.IsValid());
        }

        CHECK_FALSE(move.IsRunning());
    }

    TEST_CASE("Without a speed, or with what can't be, it is an error and nothing moves") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 0.0f });
        ErrorLog errors;
        constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
        const Vec3f goal = { 1.0f, 0.0f, 0.0f };
        CHECK_FALSE(yard.Area->MoveTo(piece, goal, {}).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(piece, goal, { .Speed = 0.0f }).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(piece, goal, { .Speed = notANumber }).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(piece, { notANumber, 0.0f, 0.0f }, { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(Entity(), goal, { .Speed = 1.0f }).IsRunning());
        CHECK(errors.Errors.size() == 5);
        yard.Run(1);
        CHECK(GetPlace(piece) == Vec3f());
    }
}
