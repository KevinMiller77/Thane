#include <doctest/doctest.h>

#include <vector>

#include <Thane.h>

#include "yard.h"

using namespace Thane;

namespace {
    const std::vector<Vec3f> s_Deck = { {}, { 4.0f, 0.0f, 0.0f } };

    struct Harbor : Yard {
        Harbor() {
            Ship = Add({}, "Ship");
            Ship.AddComponent<PathComponent>(Path(s_Deck));
        }

        Entity AddSailor(bool hasMover, float speed) {
            Entity sailor = hasMover ? AddMover({}) : Add({});
            SetSpeed(sailor, speed);

            return sailor;
        }

        void SetSpeed(Entity entity, float speed) {
            if (!entity.HasComponent<SpeedComponent>())
                entity.AddComponent<SpeedComponent>();

            entity.GetComponent<SpeedComponent>().Speed = speed;
            Area->OnUpdateRuntime(0.0f);
        }

        const Path& GetDeck() { return Ship.GetComponent<PathComponent>().GetPath(); }

        Entity Ship;
    };
}

TEST_SUITE("Moves at their own speed") {
    TEST_CASE("Every move goes at the speed of who is moved, with a mover and without") {
        for (bool hasMover : { false, true }) {
            Harbor harbor;
            Entity walker = harbor.AddSailor(hasMover, 0.5f), hunter = harbor.AddSailor(false, 0.5f), rider = harbor.AddSailor(false, 0.5f), prey = harbor.Add({ 0.0f, 90.0f, 0.0f });
            harbor.Area->MoveTo(walker, { 2.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = harbor.CountDone() });
            harbor.Area->Follow(hunter, prey, { .Speed = 4.0f });
            harbor.Area->MoveAlong(rider, Path(s_Deck), { .Seconds = 1.0f });
            harbor.Run(4);
            CHECK(IsNear(GetPlace(walker), { 1.0f, 0.0f, 0.0f }));
            CHECK(IsNear(GetPlace(hunter), { 0.0f, 1.0f, 0.0f }));
            CHECK(IsNear(GetPlace(rider), { 1.0f, 0.0f, 0.0f }));
            if (hasMover)
                CHECK(GetVelocity(walker).X == doctest::Approx(4.0f));

            harbor.Run(3);
            CHECK(harbor.Done == 0);
            harbor.Run(1);
            CHECK(harbor.Done == 1);
        }
    }

    TEST_CASE("At 0 it waits, and a ship that goes on still carries it") {
        for (bool hasMover : { false, true }) {
            for (bool shipHasMover : { false, true }) {
                Harbor harbor;
                if (shipHasMover)
                    harbor.Ship.AddComponent<MoverComponent2D>();

                Entity sailor = harbor.AddSailor(hasMover, 1.0f);
                harbor.Area->MoveAlong(sailor, harbor.GetDeck(), { .Speed = 2.0f, .TurnsAlong = true, .OnDone = harbor.CountDone() });
                harbor.Area->MoveTo(harbor.Ship, { 0.0f, 80.0f, 0.0f }, { .Speed = 8.0f });
                harbor.Run(4);
                harbor.SetSpeed(sailor, 0.0f);
                harbor.Run(4);
                CHECK(IsNear(GetPlace(sailor), { 1.0f, 8.0f, 0.0f }));
                CHECK(sailor.GetComponent<TransformComponent>().Rotation.Z == 0.0f);
                if (hasMover)
                    CHECK(GetVelocity(sailor) == Vec2f());

                harbor.SetSpeed(sailor, 1.0f);
                harbor.Run(11);
                CHECK(harbor.Done == 0);
                harbor.Run(1);
                CHECK(harbor.Done == 1);
                CHECK(IsNear(GetPlace(sailor), { 4.0f, 20.0f, 0.0f }));
            }
        }
    }

    TEST_CASE("The time of the ship counts for the way of the ship") {
        Harbor harbor;
        harbor.Ship.AddComponent<MoverComponent2D>();
        harbor.SetSpeed(harbor.Ship, 0.5f);
        Entity sailor = harbor.AddSailor(true, 0.25f);
        harbor.Area->MoveAlong(sailor, harbor.GetDeck(), { .Speed = 4.0f });
        harbor.Ship.GetComponent<MoverComponent2D>().Velocity = { 0.0f, 8.0f };
        harbor.Run(4);
        CHECK(IsNear(GetPlace(harbor.Ship), { 0.0f, 2.0f, 0.0f }));
        CHECK(IsNear(GetPlace(sailor), { 0.5f, 2.0f, 0.0f }));
    }

    TEST_CASE("The velocity of a slow sailor is only their own, however fast the ship is") {
        for (float speed : { 0.1f, 0.5f }) {
            Harbor harbor;
            Entity sailor = harbor.AddSailor(true, speed);
            harbor.Area->MoveAlong(sailor, harbor.GetDeck(), { .Speed = 2.0f });
            harbor.Area->MoveTo(harbor.Ship, { 0.0f, 80.0f, 0.0f }, { .Speed = 8.0f });
            harbor.Run(4);
            CHECK(IsNear(GetPlace(sailor), { speed, 4.0f, 0.0f }));
            CHECK(GetVelocity(sailor).X == doctest::Approx(2.0f));
            CHECK(GetVelocity(sailor).Y == doctest::Approx(0.0f));
        }
    }

    TEST_CASE("A frozen child of a ship stays on board, whichever way it is going, and goes on from there") {
        const MoveToOptions straight = { .Speed = 2.0f }, inTime = { .Seconds = 2.0f };
        for (bool shipHasMover : { false, true }) {
            for (int kind : { 0, 1, 2 }) {
                Harbor harbor;
                if (shipHasMover)
                    harbor.Ship.AddComponent<MoverComponent2D>();

                Entity sailor = harbor.Add({});
                sailor.SetParent(harbor.Ship);
                if (kind == 2)
                    harbor.Area->MoveAlong(sailor, Path(s_Deck), { .Speed = 2.0f });
                else
                    harbor.Area->MoveTo(sailor, { 4.0f, 0.0f, 0.0f }, kind == 0 ? straight : inTime);

                harbor.Run(4);
                harbor.SetSpeed(sailor, 0.0f);
                harbor.Area->MoveTo(harbor.Ship, { 0.0f, 80.0f, 0.0f }, { .Speed = 8.0f });
                for (int i = 1; i <= 4; i++) {
                    harbor.Run(1);
                    CHECK(IsNear(GetPlace(sailor), { 1.0f, (float)i, 0.0f }));
                }

                harbor.Area->MoveTo(harbor.Ship, { 0.0f, 4.0f, 0.0f }, { .Speed = 8.0f });
                harbor.SetSpeed(sailor, 1.0f);
                const Vec3f before = GetPlace(sailor);
                harbor.Run(1);
                CHECK(Vec3f::Magnitude(GetPlace(sailor) - before) == doctest::Approx(0.25f));
            }
        }
    }

    TEST_CASE("Who follows a slow mover isn't ahead of it, and MoveTo with Seconds waits where it is") {
        Harbor harbor;
        Entity prey = harbor.AddSailor(true, 0.5f), wolf = harbor.Add({ -4.0f, 0.0f, 0.0f }), lift = harbor.Add({ 0.0f, 50.0f, 0.0f });
        harbor.SetSpeed(lift, 0.0f);
        prey.GetComponent<MoverComponent2D>().Velocity = { 8.0f, 0.0f };
        harbor.Area->Follow(wolf, prey, { .Speed = 80.0f, .StopsAt = 1.0f });
        harbor.Area->MoveTo(lift, { 4.0f, 50.0f, 0.0f }, { .Seconds = 1.0f });
        harbor.Run(4);
        CHECK(IsNear(GetPlace(prey), { 2.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(wolf), { 1.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(lift), { 0.0f, 50.0f, 0.0f }));

        harbor.SetSpeed(lift, 1.0f);
        harbor.Run(4);
        CHECK(IsNear(GetPlace(lift), { 2.0f, 50.0f, 0.0f }));
    }

    TEST_CASE("One that stands still when it begins is carried from the start, and jumps onto the path only when it goes") {
        Harbor harbor;
        Entity walker = harbor.AddSailor(false, 0.0f), rider = harbor.Add({ 0.0f, 5.0f, 0.0f });
        harbor.SetSpeed(rider, 0.0f);
        harbor.Area->MoveAlong(walker, harbor.GetDeck(), { .Speed = 2.0f });
        harbor.Area->MoveAlong(rider, Path(s_Deck), { .Seconds = 2.0f });
        harbor.Run(1);
        harbor.Ship.GetComponent<TransformComponent>().Translation.Y = 3.0f;
        harbor.Run(1);
        CHECK(IsNear(GetPlace(walker), { 0.0f, 3.0f, 0.0f }));
        CHECK(IsNear(GetPlace(rider), { 0.0f, 5.0f, 0.0f }));

        harbor.SetSpeed(rider, 1.0f);
        harbor.Run(4);
        CHECK(IsNear(GetPlace(rider), { 1.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Carried against a wall it stops there, isn't reported as blocked, and doesn't arrive while it stands still") {
        Harbor harbor;
        Entity sailor = harbor.AddSailor(true, 0.0f), there = harbor.AddSailor(false, 0.0f);
        harbor.AddWall({ 0.0f, 3.0f, 0.0f }, { 8.0f, 1.0f });
        int blocked = 0;
        harbor.Area->MoveAlong(sailor, harbor.GetDeck(), { .Speed = 2.0f, .OnBlocked = [&] { blocked++; }, .BlockedAfter = 0.0f });
        harbor.Area->MoveTo(there, {}, { .Speed = 1.0f, .OnDone = harbor.CountDone() });
        harbor.Area->MoveTo(harbor.Ship, { 0.0f, 80.0f, 0.0f }, { .Speed = 8.0f });
        harbor.Run(8);
        CHECK(GetPlace(sailor).Y == doctest::Approx(2.0f).epsilon(0.02));
        CHECK(blocked == 0);
        CHECK(harbor.Done == 0);

        harbor.SetSpeed(there, 1.0f);
        harbor.Run(1);
        CHECK(harbor.Done == 1);
    }
}
