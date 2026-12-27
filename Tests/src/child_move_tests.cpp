#include <doctest/doctest.h>

#include <Thane.h>

#include "yard.h"

using namespace Thane;

namespace {
    struct Voyage : Yard {
        Voyage(const Vec2f& velocity) {
            Carrier = AddMover({});
            Carrier.GetComponent<MoverComponent2D>().Velocity = velocity;
        }

        Entity AddChild(const Vec3f& place) {
            Entity child = Add(place);
            child.SetParent(Carrier);

            return child;
        }

        std::function<void()> CountBlocked() {
            return [this] { Blocked++; };
        }

        int Blocked = 0;
        Entity Carrier;
    };
}

TEST_SUITE("Moves of a child") {
    TEST_CASE("A lamp of a hero who walks gets to its place in the world at its speed, and isn't blocked") {
        for (bool hasSeconds : { false, true }) {
            Voyage walk({ 4.0f, 0.0f });
            Entity lamp = walk.AddChild({ 0.0f, 1.0f, 0.0f });
            MoveToOptions options = { .OnDone = walk.CountDone(), .OnBlocked = walk.CountBlocked(), .BlockedAfter = Step };
            (hasSeconds ? options.Seconds : options.Speed) = hasSeconds ? 1.0f : 8.0f;
            walk.Area->MoveTo(lamp, { 4.0f, 1.0f, 0.0f }, options);
            for (int i = 0; i < 20 && walk.Done == 0; i++)
                walk.Run(1);

            CHECK(walk.Done == 1);
            CHECK(walk.Blocked == 0);
            CHECK(IsNear(GetPlace(lamp), { 4.0f, 1.0f, 0.0f }));
            CHECK(GetPlace(walk.Carrier).X == doctest::Approx(hasSeconds ? 4.0f : 1.5f));

            walk.Run(1);
            CHECK(IsNear(GetPlace(lamp), { 4.5f, 1.0f, 0.0f }));
        }
    }

    TEST_CASE("Who walks to the stern of a ship that sails faster isn't blocked, and walks at their own speed") {
        Voyage voyage({ 8.0f, 0.0f });
        Entity sailor = voyage.AddChild({ 3.0f, 0.0f, 0.0f });
        voyage.Area->MoveTo(sailor, { -90.0f, 0.0f, 0.0f }, { .Speed = 2.0f, .OnBlocked = voyage.CountBlocked(), .BlockedAfter = Step });
        voyage.Run(12);
        CHECK(voyage.Blocked == 0);
        CHECK(IsNear(GetPlace(voyage.Carrier), { 12.0f, 0.0f, 0.0f }));
        CHECK(IsNear(sailor.GetComponent<TransformComponent>().Translation, { 0.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Along a path in the world it is on the path in every step, whatever its parent does") {
        Voyage voyage({ 0.0f, 8.0f });
        Entity gull = voyage.AddChild({});
        voyage.Area->MoveAlong(gull, Path({ {}, { 4.0f, 0.0f, 0.0f } }), { .Speed = 2.0f, .OnDone = voyage.CountDone(), .OnBlocked = voyage.CountBlocked(), .BlockedAfter = Step });
        for (int i = 1; i <= 16; i++) {
            CHECK(voyage.Done == 0);
            voyage.Run(1);
            CHECK(IsNear(GetPlace(gull), { 0.25f * (float)i, 0.0f, 0.0f }));
        }

        CHECK(voyage.Done == 1);
        CHECK(voyage.Blocked == 0);
    }

    TEST_CASE("A child that follows isn't a step behind, whether the other one stands, walks or has the same parent") {
        Voyage voyage({ 8.0f, 0.0f });
        Entity rock = voyage.Add({ 0.0f, 9.0f, 0.0f }), prey = voyage.AddMover({ 0.0f, 20.0f, 0.0f }), mast = voyage.AddChild({ 0.0f, 3.0f, 0.0f });
        prey.GetComponent<MoverComponent2D>().Velocity = { -4.0f, 0.0f };
        for (Entity other : { rock, prey, mast }) {
            Entity wolf = voyage.AddChild({});
            voyage.Area->Follow(wolf, other, { .Speed = 900.0f, .StopsAt = 1.0f, .OnBlocked = voyage.CountBlocked(), .BlockedAfter = Step });
            voyage.Run(3);
            CHECK(Vec3f::Magnitude(GetPlace(other) - GetPlace(wolf)) == doctest::Approx(1.0f));
        }

        CHECK(voyage.Blocked == 0);
    }

    TEST_CASE("It also arrives when a wall stops its parent") {
        for (bool isAlongPath : { false, true }) {
            Voyage walk({ 8.0f, 0.0f });
            walk.AddWall({ 1.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
            Entity lamp = walk.AddChild({ 0.0f, 1.0f, 0.0f });
            if (isAlongPath)
                walk.Area->MoveAlong(lamp, Path({ { 0.0f, 1.0f, 0.0f }, { 0.0f, 3.0f, 0.0f } }), { .Speed = 2.0f, .OnDone = walk.CountDone() });
            else
                walk.Area->MoveTo(lamp, { 0.0f, 3.0f, 0.0f }, { .Speed = 2.0f, .OnDone = walk.CountDone() });

            walk.Run(12);
            CHECK(walk.Done == 1);
            CHECK(IsNear(GetPlace(lamp), { 0.0f, 3.0f, 0.0f }));
        }
    }
}
