#include <doctest/doctest.h>

#include <vector>

#include <Thane.h>

#include "yard.h"

using namespace Thane;

namespace {
    Path MakeLine(float y, float length) {
        return Path({ { 0.0f, y, 0.0f }, { length, y, 0.0f } });
    }

    std::function<void(int)> Note(std::vector<int>& points) {
        return [&points](int point) { points.push_back(point); };
    }
}

TEST_SUITE("Who is carried by a path") {
    TEST_CASE("Its own path, or that of its child, is only the line it is at the start") {
        for (bool hasMover : { false, true }) {
            for (bool isOnChild : { false, true }) {
                Yard yard;
                Entity guard = hasMover ? yard.AddMover({}) : yard.Add({}), sign = yard.Add({}, "Sign");
                sign.SetParent(guard);

                Entity owner = isOnChild ? sign : guard;
                owner.AddComponent<PathComponent>(MakeLine(0.0f, 4.0f));
                yard.Area->MoveAlong(guard, owner.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f, .OnDone = yard.CountDone() });
                for (int i = 1; i <= 3; i++) {
                    yard.Run(1);
                    CHECK(IsNear(GetPlace(guard), { 0.25f * (float)i, 0.0f, 0.0f }));
                }

                yard.Run(13);
                CHECK(yard.Done == 1);
                CHECK(IsNear(GetPlace(guard), { 4.0f, 0.0f, 0.0f }));
            }
        }
    }

    TEST_CASE("A child of the ship isn't carried twice, also when the ship turns") {
        for (bool hasMover : { false, true }) {
            Ship ship;
            if (hasMover)
                ship.Hull.AddComponent<MoverComponent2D>().Velocity = { 0.0f, 8.0f };

            Entity sailor = ship.Add({});
            sailor.SetParent(ship.Hull);
            ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .OnDone = ship.CountDone() });
            for (int i = 1; i <= 4; i++) {
                if (!hasMover)
                    ship.GetHullPlace().Y += 1.0f;

                ship.Run(1);
                CHECK(IsNear(GetPlace(sailor), { 0.25f * (float)i, 1.0f * (float)i, 0.0f }));
            }

            ship.Hull.GetComponent<TransformComponent>().Rotation.Z = MATH_PI * 0.5f;
            ship.Run(1);
            CHECK(IsNear(sailor.GetComponent<TransformComponent>().Translation, { 1.25f, 0.0f, 0.0f }));
            ship.Run(11);
            CHECK(ship.Done == 1);
        }
    }

    TEST_CASE("The path can be on a child of a ship with a mover") {
        Ship ship;
        ship.Hull.AddComponent<MoverComponent2D>().Velocity = { 0.0f, 8.0f };
        Entity deck = ship.Add({}, "Deck"), sailor = ship.Add({}), guard = ship.AddMover({});
        deck.SetParent(ship.Hull);
        deck.AddComponent<PathComponent>(MakeLine(0.0f, 4.0f));
        for (Entity walker : { sailor, guard })
            ship.Area->MoveAlong(walker, deck.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f });

        ship.Run(4);
        CHECK(IsNear(GetPlace(ship.Hull), { 0.0f, 4.0f, 0.0f }));
        CHECK(IsNear(GetPlace(sailor), { 1.0f, 4.0f, 0.0f }));
        CHECK(IsNear(GetPlace(guard), { 1.0f, 4.0f, 0.0f }));
    }

    TEST_CASE("Its component stays the same path when others are removed") {
        Yard yard;
        Entity other = yard.Add({}, "Other"), last = yard.Add({}, "Last"), sailor = yard.Add({});
        other.AddComponent<PathComponent>(MakeLine(9.0f, 1.0f));
        last.AddComponent<PathComponent>(MakeLine(0.0f, 4.0f));
        yard.Area->MoveAlong(sailor, last.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f });
        yard.Run(4);
        yard.Area->RemoveEntity(other);
        last.GetComponent<TransformComponent>().Translation.Y = 30.0f;
        yard.Run(1);
        CHECK(IsNear(GetPlace(sailor), { 1.25f, 30.0f, 0.0f }));
    }

    TEST_CASE("Another path is walked to, and gone along at the same distance. A copy in another entity is a path of its own") {
        Ship ship;
        Entity sailor = ship.Add({}), copy = ship.Add({ 0.0f, 50.0f, 0.0f }, "Copy"), guard = ship.Add({});
        copy.AddComponent<PathComponent>(ship.GetPath());
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f });
        ship.Area->MoveAlong(guard, copy.GetComponent<PathComponent>().GetPath(), { .Seconds = 2.0f });
        ship.Run(8);
        CHECK(IsNear(GetPlace(guard), { 2.0f, 50.0f, 0.0f }));

        ship.Hull.GetComponent<PathComponent>() = MakeLine(1.0f, 8.0f);
        ship.Run(4);
        CHECK(IsNear(GetPlace(sailor), { 2.0f, 1.0f, 0.0f }));
        ship.Run(4);
        CHECK(IsNear(GetPlace(sailor), { 3.0f, 1.0f, 0.0f }));
    }

    TEST_CASE("A path kept from a scene that is gone is only a line") {
        Path kept;
        {
            Ship ship;
            kept = ship.GetPath();
        }

        Yard yard;
        Entity piece = yard.Add({});
        yard.Area->MoveAlong(piece, kept, { .Speed = 2.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(piece), { 1.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("When it gets larger, StartsAt and what is passed grow with it") {
        Ship ship;
        std::vector<int> points;
        ship.Hull.GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 3.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } });
        Entity sailor = ship.Add({ 2.0f, 0.0f, 0.0f });
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .StartsAt = 2.0f, .OnPoint = Note(points) });
        ship.Run(2);
        ship.Hull.GetComponent<TransformComponent>().Scale = { 3.0f, 1.0f, 1.0f };
        ship.Run(1);
        CHECK(IsNear(GetPlace(sailor), { 7.75f, 0.0f, 0.0f }));
        CHECK(points.empty());
        ship.Run(5);
        CHECK(points == std::vector<int> { 1 });
    }

    TEST_CASE("While the ship has no size they wait, and go on where they were") {
        Ship ship;
        Entity sailor = ship.Add({ 1.0f, 0.0f, 0.0f });
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .StartsAt = 1.0f, .OnDone = ship.CountDone() });
        ship.Run(4);
        ship.Hull.GetComponent<TransformComponent>().Scale = {};
        ship.Run(3);
        CHECK(ship.Done == 0);
        ship.Hull.GetComponent<TransformComponent>().Scale = { 1.0f, 1.0f, 1.0f };
        ship.Run(1);
        CHECK(IsNear(GetPlace(sailor), { 2.25f, 0.0f, 0.0f }));
        ship.Run(7);
        CHECK(ship.Done == 1);
    }

    TEST_CASE("On a ship that has no size yet they wait, and begin once it has one") {
        for (bool hasSeconds : { false, true }) {
            Ship ship;
            ship.Hull.GetComponent<TransformComponent>().Scale = {};
            Entity sailor = ship.Add({ 1.0f, 0.0f, 0.0f });
            MoveAlongOptions options = { .StartsAt = 1.0f, .OnDone = ship.CountDone() };
            (hasSeconds ? options.Seconds : options.Speed) = hasSeconds ? 1.5f : 2.0f;
            ship.Area->MoveAlong(sailor, ship.GetPath(), options);
            ship.Run(3);
            CHECK(ship.Done == 0);
            CHECK(IsNear(GetPlace(sailor), { hasSeconds ? 0.0f : 1.0f, 0.0f, 0.0f }));

            ship.Hull.GetComponent<TransformComponent>().Scale = { 1.0f, 1.0f, 1.0f };
            ship.Run(1);
            CHECK(IsNear(GetPlace(sailor), { 1.25f, 0.0f, 0.0f }));
            ship.Run(10);
            CHECK(ship.Done == 0);
            ship.Run(1);
            CHECK(ship.Done == 1);
            CHECK(IsNear(GetPlace(sailor), { 4.0f, 0.0f, 0.0f }));
        }
    }

    TEST_CASE("Finished while the ship has no size, they are where it is") {
        for (int steps : { 0, 4 }) {
            Ship ship;
            Entity sailor = ship.Add({});
            TimeHandle move = ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .OnDone = ship.CountDone() });
            ship.Run(steps);
            ship.GetHullPlace().Y = 30.0f;
            ship.Hull.GetComponent<TransformComponent>().Scale = {};
            move.Finish();
            CHECK(ship.Done == 1);
            CHECK(IsNear(GetPlace(sailor), { 0.0f, 30.0f, 0.0f }));
        }
    }

    TEST_CASE("Who gets another parent on the way, or none any more, goes on from where they are") {
        for (bool isLeaving : { false, true }) {
            Yard yard;
            Entity ship = yard.Add({ 100.0f, 0.0f, 0.0f }, "Ship"), sailor = yard.Add({ 100.0f, 0.0f, 0.0f });
            const auto change = [&](bool leaves) {
                const Vec3f place = GetPlace(sailor);
                if (leaves)
                    sailor.ClearParent();
                else
                    sailor.SetParent(ship);

                sailor.SetWorldTranslation(place);
            };

            if (isLeaving)
                change(false);

            const Path quay({ { 100.0f, 0.0f, 0.0f }, { 101.0f, 0.0f, 0.0f }, { 103.0f, 0.0f, 0.0f } });
            yard.Area->MoveAlong(sailor, quay, { .Speed = 2.0f, .OnPoint = [&](int point) { change(point == 1 ? isLeaving : !isLeaving); }, .OnDone = yard.CountDone() });
            for (int i = 1; i <= 12; i++) {
                CHECK(yard.Done == 0);
                yard.Run(1);
                CHECK(IsNear(GetPlace(sailor), { 100.0f + 0.25f * (float)i, 0.0f, 0.0f }));
            }

            CHECK(yard.Done == 1);
        }
    }

    TEST_CASE("Another path on the way back is gone along at the same distance") {
        Ship ship;
        std::vector<int> points;
        Entity sailor = ship.Add({});
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .Times = 2, .GoesBack = true, .OnPoint = Note(points) });
        ship.Run(20);
        CHECK(IsNear(GetPlace(sailor), { 3.0f, 0.0f, 0.0f }));

        ship.Hull.GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f }, { 8.0f, 0.0f, 0.0f } });
        points.clear();
        ship.Run(1);
        CHECK(IsNear(GetPlace(sailor), { 2.75f, 0.0f, 0.0f }));
        ship.Run(11);
        CHECK(IsNear(GetPlace(sailor), {}));
        CHECK(points == std::vector<int> { 1, 0 });
    }

    TEST_CASE("Another closed path begins at a distance that it has") {
        Ship ship;
        std::vector<int> points;
        const auto makeSquare = [](float side) { return Path({ {}, { side, 0.0f, 0.0f }, { side, side, 0.0f }, { 0.0f, side, 0.0f } }, { .IsClosed = true }); };
        ship.Hull.GetComponent<PathComponent>() = makeSquare(4.0f);
        Entity sailor = ship.Add({ 0.0f, 3.0f, 0.0f });
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .StartsAt = 13.0f, .OnPoint = Note(points), .OnDone = ship.CountDone() });
        ship.Run(1);
        ship.Hull.GetComponent<PathComponent>() = makeSquare(1.0f);
        ship.Run(40);
        CHECK(ship.Done == 1);
        CHECK(IsNear(GetPlace(sailor), { 1.0f, 0.0f, 0.0f }));
        CHECK(points == std::vector<int> { 2, 3, 0, 1 });
    }

    TEST_CASE("With Seconds another path is gone along for the time that is left, and its points come") {
        Ship ship;
        std::vector<int> points;
        Entity sailor = ship.Add({});
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Seconds = 2.0f, .OnPoint = Note(points), .OnDone = ship.CountDone() });
        ship.Run(12);
        ship.Hull.GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 1.6f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f } });
        ship.Run(12);
        CHECK(IsNear(GetPlace(sailor), { 1.5f, 0.0f, 0.0f }));
        ship.Run(4);
        CHECK(ship.Done == 1);
        CHECK(IsNear(GetPlace(sailor), { 2.0f, 0.0f, 0.0f }));
        CHECK(points == std::vector<int> { 1, 2 });
    }

    TEST_CASE("On a ship that moves, a mast in the way is noticed, and who walks to the path looks where they walk") {
        Ship ship;
        int blocked = 0;
        ship.Hull.GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 0.0f, 9.0f, 0.0f } });
        ship.AddWall({ 0.0f, 1.0f, 0.0f }, { 900.0f, 1.0f });
        Entity sailor = ship.AddMover({}), late = ship.Add({ 0.0f, -9.0f, 0.0f });
        ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .OnBlocked = [&] { blocked++; }, .BlockedAfter = 0.5f });
        ship.Area->MoveAlong(late, ship.GetPath(), { .Speed = 1.0f, .TurnsAlong = true });
        for (int i = 0; i < 8; i++) {
            ship.GetHullPlace().X += 1.0f;
            ship.Run(1);
        }

        CHECK(blocked == 1);
        CHECK(GetPlace(sailor).X == doctest::Approx(8.0f));
        CHECK(late.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(MATH_PI * 0.5f));
    }

    TEST_CASE("A path that was kept is only a line once the entity has another one, or is gone") {
        for (bool isGone : { false, true }) {
            Ship ship;
            const Path kept = ship.GetPath();
            if (isGone)
                ship.Area->RemoveEntity(ship.Hull);
            else
                ship.Hull.GetComponent<PathComponent>() = MakeLine(30.0f, 4.0f);

            Entity sailor = ship.Add({});
            ship.Area->MoveAlong(sailor, kept, { .Speed = 2.0f });
            ship.Run(4);
            CHECK(IsNear(GetPlace(sailor), { 1.0f, 0.0f, 0.0f }));
        }
    }
}
