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
}
