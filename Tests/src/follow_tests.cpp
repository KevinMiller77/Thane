#include <doctest/doctest.h>

#include <Thane.h>

#include "error_log.h"
#include "yard.h"

using namespace Thane;

TEST_SUITE("Follow") {
    TEST_CASE("It goes after the other one, waits when it is close enough, and goes on when that one leaves") {
        Yard yard;
        for (bool hasMover : { false, true }) {
            Entity prey = yard.Add({ 4.0f, 0.0f, 3.0f }), wolf = hasMover ? yard.AddMover({ 0.0f, 0.0f, 0.0f }) : yard.Add({ 0.0f, 0.0f, 0.0f });
            const TimeHandle hunt = yard.Area->Follow(wolf, prey, { .Speed = 4.0f, .StopsAt = 1.0f });
            yard.Run(3);
            CHECK(IsNear(GetPlace(wolf), { 1.5f, 0.0f, 0.0f }));
            yard.Run(20);
            CHECK(IsNear(GetPlace(wolf), { 3.0f, 0.0f, 0.0f }));
            CHECK(hunt.IsRunning());
            if (hasMover)
                CHECK(GetVelocity(wolf) == Vec2f());

            prey.GetComponent<TransformComponent>().Translation = { 3.0f, 9.0f, 3.0f };
            yard.Run(2);
            CHECK(IsNear(GetPlace(wolf), { 3.0f, 1.0f, 0.0f }));
            yard.Area->RemoveEntity(wolf);
        }
    }

    TEST_CASE("Who is followed moves first, so nobody is a step behind, whoever was started first") {
        Yard yard;
        Entity prey = yard.Add({ 2.0f, 0.0f, 0.0f }), wolf = yard.Add({ 0.0f, 0.0f, 0.0f });
        yard.Area->Follow(wolf, prey, { .Speed = 80.0f, .StopsAt = 1.0f });
        yard.Area->MoveTo(prey, { 9.0f, 0.0f, 0.0f }, { .Speed = 2.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(prey), { 3.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(wolf), { 2.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Who follows a mover isn't a step behind either") {
        Yard yard;
        Entity prey = yard.AddMover({ 8.0f, 0.0f, 0.0f });
        prey.GetComponent<MoverComponent2D>().Velocity = { 0.0f, 8.0f };
        for (Entity wolf : { yard.Add({ 6.0f, 0.0f, 0.0f }), yard.AddMover({ 10.0f, 0.0f, 0.0f }) }) {
            yard.Area->Follow(wolf, prey, { .Speed = 80.0f, .StopsAt = 1.5f });
            yard.Run(3);
            CHECK(Vec3f::Magnitude(GetPlace(prey) - GetPlace(wolf)) == doctest::Approx(1.5f));
        }
    }

    TEST_CASE("When it has picked up what it goes after, it stops, and OnBlocked is called") {
        Yard yard;
        Entity prey = yard.Add({ 4.0f, 0.0f, 0.0f }), wolf = yard.Add({});
        const TimeHandle hunt = yard.Area->Follow(wolf, prey, { .Speed = 4.0f, .OnBlocked = yard.CountDone() });
        yard.Run(1);
        prey.SetParent(wolf);
        yard.Run(3);
        CHECK(yard.Done == 1);
        CHECK_FALSE(hunt.IsRunning());
        CHECK(IsNear(GetPlace(wolf), { 0.5f, 0.0f, 0.0f }));
    }

    TEST_CASE("Two can go after each other") {
        Yard yard;
        Entity first = yard.Add({ 0.0f, 0.0f, 0.0f }), second = yard.Add({ 8.0f, 0.0f, 0.0f });
        yard.Area->Follow(first, second, { .Speed = 2.0f, .StopsAt = 1.0f });
        yard.Area->Follow(second, first, { .Speed = 2.0f, .StopsAt = 1.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(first), { 1.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(second), { 7.0f, 0.0f, 0.0f }));
        yard.Run(30);
        CHECK(Vec3f::Magnitude(GetPlace(second) - GetPlace(first)) == doctest::Approx(1.0f));
    }

    TEST_CASE("TurnsAlong looks where it goes, and keeps it while it waits") {
        Yard yard;
        Entity prey = yard.Add({ 100.3f, 100.7f, 0.0f }), wolf = yard.Add({ 100.3f, 93.1f, 0.0f });
        yard.Area->Follow(wolf, prey, { .Speed = 3.7f, .TurnsAlong = true });
        for (int i = 0; i < 40; i++) {
            yard.Run(1);
            CHECK(wolf.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(MATH_PI * 0.5f));
        }
    }

    TEST_CASE("If the other one is gone it stops, and OnBlocked is called") {
        Yard yard;
        Entity prey = yard.Add({ 4.0f, 0.0f, 0.0f }), wolf = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        int blocked = 0;
        const TimeHandle hunt = yard.Area->Follow(wolf, prey, { .Speed = 4.0f, .OnBlocked = [&] { blocked++; } });
        yard.Run(1);
        yard.Area->RemoveEntity(prey);
        yard.Run(3);
        CHECK(blocked == 1);
        CHECK_FALSE(hunt.IsRunning());
        CHECK(GetVelocity(wolf) == Vec2f());
        CHECK(IsNear(GetPlace(wolf), { 0.5f, 0.0f, 0.0f }));
    }

    TEST_CASE("A wall blocks it, but who waits isn't blocked") {
        Yard yard;
        Entity prey = yard.Add({ 6.0f, 0.0f, 0.0f }), wolf = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        int blocked = 0;
        yard.Area->Follow(wolf, prey, { .Speed = 4.0f, .StopsAt = 5.0f, .OnBlocked = [&] { blocked++; }, .BlockedAfter = 0.5f });
        yard.Run(20);
        CHECK(blocked == 0);

        yard.AddWall({ 2.5f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        prey.GetComponent<TransformComponent>().Translation.X = 20.0f;
        yard.Run(20);
        CHECK(blocked == 1);
    }

    TEST_CASE("Finish ends it where it is, because it has no end to be put at") {
        Yard yard;
        Entity prey = yard.Add({ 4.0f, 0.0f, 0.0f }), wolf = yard.Add({ 0.0f, 0.0f, 0.0f });
        TimeHandle hunt = yard.Area->Follow(wolf, prey, { .Speed = 4.0f });
        yard.Run(1);
        CHECK(hunt.GetProgress() == 0.0f);
        hunt.Finish();
        CHECK_FALSE(hunt.IsRunning());
        yard.Run(3);
        CHECK(IsNear(GetPlace(wolf), { 0.5f, 0.0f, 0.0f }));
    }

    TEST_CASE("Itself, its own child, nobody, somebody in another scene or a wrong option is an error") {
        Yard yard, other;
        Entity wolf = yard.Add({ 0.0f, 0.0f, 0.0f }), tail = yard.Add({ 1.0f, 0.0f, 0.0f }), prey = yard.Add({ 4.0f, 0.0f, 0.0f });
        tail.SetParent(wolf);
        ErrorLog errors;
        CHECK_FALSE(yard.Area->Follow(wolf, wolf, { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, tail, { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, Entity(), { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(Entity(), prey, { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, other.Add({ 1.0f, 0.0f, 0.0f }), { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, prey, {}).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, prey, { .Speed = -1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->Follow(wolf, prey, { .Speed = 1.0f, .StopsAt = -1.0f }).IsRunning());
        REQUIRE(errors.Errors.size() == 8);
        CHECK(errors.Errors[1].find(wolf.GetName() + " is to go after " + tail.GetName()) != std::string::npos);
    }

    TEST_CASE("A child can go after its parent") {
        Yard yard;
        Entity ship = yard.Add({ 0.0f, 0.0f, 0.0f }), gull = yard.Add({ 4.0f, 0.0f, 0.0f });
        gull.SetParent(ship);
        yard.Area->Follow(gull, ship, { .Speed = 4.0f, .StopsAt = 1.0f });
        yard.Run(2);
        CHECK(IsNear(GetPlace(gull), { 3.0f, 0.0f, 0.0f }));
        yard.Run(20);
        CHECK(IsNear(GetPlace(gull), { 1.0f, 0.0f, 0.0f }));
    }
}
