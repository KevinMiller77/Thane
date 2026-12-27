#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"
#include "yard.h"

using namespace Thane;

namespace {
    const Path s_Line({ { 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } });
    const Path s_Square({ {}, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } }, { .IsClosed = true });
    std::function<void()> s_OnPressed;

    class PressurePlate : public NativeScript {
    protected:
        void OnOverlapBegin(const Contact2D& contact) override {
            if (s_OnPressed)
                s_OnPressed();
        }
    };
}

TEST_SUITE("Moves at the edges") {
    TEST_CASE("StartsAt before or past the path begins at its end, and round a closed one goes on counting") {
        struct Case { Path Along; float StartsAt; Vec3f After; };
        const Case cases[] = {
            { s_Line, -3.0f, { 0.5f, 0.0f, 0.0f } },
            { s_Line, 9.0f, { 4.0f, 0.0f, 0.0f } },
            { s_Square, -0.75f, { 0.0f, 0.25f, 0.0f } },
            { s_Square, 9.25f, { 1.0f, 0.75f, 0.0f } },
        };

        for (const Case& one : cases) {
            Yard yard;
            Entity piece = yard.Add({});
            yard.Area->MoveAlong(piece, one.Along, { .Seconds = one.Along.GetLength() * 0.5f, .StartsAt = one.StartsAt });
            yard.Run(2);
            CHECK(IsNear(GetPlace(piece), one.After));
        }
    }

    TEST_CASE("A lift with a collider gives no warning that a script moves it, also when its parent is moved") {
        Yard yard;
        Entity lift = yard.AddWall({ 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f }), rail = yard.AddWall({ 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f });
        rail.SetParent(lift);
        yard.Area->MoveTo(lift, { 90.0f, 0.0f, 0.0f }, { .Speed = 1.0f });
        WarningLog warnings;
        yard.Run(400);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("Blocked twice, but never long enough, isn't reported") {
        Yard yard;
        Entity walker = yard.AddMover({}), wall = yard.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        yard.Area->MoveTo(walker, { 80.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnBlocked = yard.CountDone(), .BlockedAfter = 0.5f });
        yard.Run(5);
        wall.GetComponent<TransformComponent>().Translation.X = 3.0f;
        yard.Run(5);
        CHECK(yard.Done == 0);
        yard.Run(1);
        CHECK(yard.Done == 1);
    }

    TEST_CASE("A mover jumps to the path with Seconds, and to its start in each round of an open one, also past a wall") {
        Yard yard;
        Entity late = yard.AddMover({ 0.0f, 9.0f, 0.0f }), cloud = yard.AddMover({ 0.0f, -9.0f, 0.0f });
        yard.AddWall({ 0.0f, 5.0f, 0.0f }, { 90.0f, 1.0f });
        yard.Area->MoveAlong(late, s_Line, { .Seconds = 2.0f });
        yard.Run(1);
        CHECK(IsNear(GetPlace(late), { 0.25f, 0.0f, 0.0f }));

        yard.Area->MoveAlong(cloud, Path({ { 0.0f, -9.0f, 0.0f }, { 4.0f, -9.0f, 0.0f } }), { .Speed = 2.0f, .Times = Forever });
        yard.Run(18);
        CHECK(IsNear(GetPlace(cloud), { 0.5f, -9.0f, 0.0f }));
    }

    TEST_CASE("Seen by a camera in depth, it goes there in all three directions without a mesh too") {
        Yard yard;
        Entity light = yard.Add({}), camera = yard.Add({});
        camera.AddComponent<CameraComponent>().Camera.SetPerspective(60.0f, 0.1f, 100.0f);
        yard.Area->OnUpdateRuntime(0.0f);
        yard.Area->MoveTo(light, { 0.0f, 3.0f, 4.0f }, { .Speed = 5.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(light), { 0.0f, 1.5f, 2.0f }));
    }

    TEST_CASE("OnDone can start the next one, and OnBlocked can remove what is moved") {
        Yard yard;
        Entity walker = yard.AddMover({}), stuck = yard.AddMover({ 0.0f, 20.0f, 0.0f });
        yard.AddWall({ 2.0f, 20.0f, 0.0f }, { 1.0f, 8.0f });
        yard.Area->MoveTo(walker, { 1.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = [&] { yard.Area->MoveTo(walker, { 1.0f, 1.0f, 0.0f }, { .Speed = 4.0f, .OnDone = yard.CountDone() }); } });
        yard.Area->MoveTo(stuck, { 9.0f, 20.0f, 0.0f }, { .Speed = 4.0f, .OnBlocked = [&] { yard.Area->RemoveEntity(stuck); } });
        yard.Run(20);
        CHECK(yard.Done == 1);
        CHECK(IsNear(GetPlace(walker), { 1.0f, 1.0f, 0.0f }));
        CHECK_FALSE(stuck.IsValid());
    }

    TEST_CASE("When what it goes after is gone, OnBlocked can send it somewhere else") {
        Yard yard;
        Entity prey = yard.Add({ 9.0f, 0.0f, 0.0f }), wolf = yard.AddMover({});
        TimeHandle wayBack;
        yard.Area->Follow(wolf, prey, { .Speed = 4.0f, .OnBlocked = [&] { wayBack = yard.Area->MoveTo(wolf, {}, { .Speed = 4.0f, .OnDone = yard.CountDone() }); } });
        yard.Run(4);
        yard.Area->RemoveEntity(prey);
        yard.Run(1);
        CHECK(wayBack.IsRunning());
        CHECK(wayBack.GetProgress() == 0.0f);
        yard.Run(5);
        CHECK(yard.Done == 1);
        CHECK(IsNear(GetPlace(wolf), {}));
        CHECK(GetVelocity(wolf) == Vec2f());
    }

    TEST_CASE("Started when someone steps on a button, each of the three begins in the next step") {
        const std::function<TimeHandle(Yard&, Entity, Entity)> starts[] = {
            [](Yard& yard, Entity lift, Entity) { return yard.Area->MoveTo(lift, { 0.0f, 9.0f, 0.0f }, { .Speed = 2.0f, .OnBlocked = yard.CountDone(), .BlockedAfter = 0.0f }); },
            [](Yard& yard, Entity lift, Entity) { return yard.Area->MoveTo(lift, { 0.0f, 9.0f, 0.0f }, { .Seconds = 4.5f, .OnBlocked = yard.CountDone(), .BlockedAfter = 0.0f }); },
            [](Yard& yard, Entity lift, Entity) { return yard.Area->MoveAlong(lift, Path({ {}, { 0.0f, 9.0f, 0.0f } }), { .Speed = 2.0f, .OnBlocked = yard.CountDone(), .BlockedAfter = 0.0f }); },
            [](Yard& yard, Entity lift, Entity star) { return yard.Area->Follow(lift, star, { .Speed = 2.0f, .OnBlocked = yard.CountDone(), .BlockedAfter = 0.0f }); },
        };

        for (const auto& start : starts) {
            Yard yard;
            Entity lift = yard.Add({}), star = yard.Add({ 0.0f, 9.0f, 0.0f }), hero = yard.AddMover({ 20.0f, 0.0f, 0.0f }), button = yard.Add({ 21.5f, 0.0f, 0.0f });
            button.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Trigger, "Top" });
            button.AddComponent<NativeScriptComponent>().Bind<PressurePlate>();
            hero.GetComponent<MoverComponent2D>().Velocity = { 8.0f, 0.0f };

            TimeHandle ride;
            s_OnPressed = [&] { ride = start(yard, lift, star); };
            yard.Run(1);
            s_OnPressed = nullptr;
            REQUIRE(ride.IsRunning());
            CHECK(ride.GetProgress() == 0.0f);
            CHECK(IsNear(GetPlace(lift), {}));
            yard.Run(1);
            CHECK(IsNear(GetPlace(lift), { 0.0f, 0.25f, 0.0f }));
            CHECK(yard.Done == 0);
        }
    }

    TEST_CASE("Finished right after the ship was moved, they are at the end where it is now, and stay if the path is gone") {
        for (bool isGone : { false, true }) {
            Ship ship;
            Entity sailor = ship.Add({});
            TimeHandle move = ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .OnDone = ship.CountDone() });
            ship.Run(4);
            ship.GetHullPlace().Y = 30.0f;
            if (isGone)
                ship.Hull.RemoveComponent<PathComponent>();

            move.Finish();
            CHECK(ship.Done == 1);
            CHECK(IsNear(GetPlace(sailor), isGone ? Vec3f(1.0f, 0.0f, 0.0f) : Vec3f(4.0f, 30.0f, 0.0f)));
        }
    }
}

TEST_SUITE("Ships in a sequence") {
    TEST_CASE("Skipped, who walks on a ship is at the end where the ship is then, whoever was added first") {
        for (bool isShipFirst : { true, false }) {
            for (bool isChange : { true, false }) {
                for (int steps : { 0, 2 }) {
                    Ship ship;
                    Entity sailor = ship.Add({}), flag = ship.Add({ 0.0f, 1.0f, 0.0f });
                    flag.SetParent(ship.Hull);
                    const auto sail = [&](Sequence& both) {
                        if (isChange)
                            both.AnimateValue(ship.Hull, &TransformComponent::Translation, { 0.0f, 50.0f, 0.0f }, { .Seconds = 9.0f });
                        else
                            both.MoveTo(ship.Hull, { 0.0f, 50.0f, 0.0f }, { .Speed = 1.0f });
                    };
                    const auto walk = [&](Sequence& both) {
                        both.MoveAlong(sailor, ship.GetPath(), { .Speed = 1.0f }).MoveTo(flag, { 7.0f, 7.0f, 0.0f }, { .Speed = 1.0f });
                    };

                    Sequence intro = ship.Area->StartSequence().Together([&](Sequence& both) {
                        isShipFirst ? sail(both) : walk(both);
                        isShipFirst ? walk(both) : sail(both);
                    });
                    for (int i = 0; i < steps; i++) {
                        ship.Run(1);
                        ship.Area->OnUpdateRuntime(Step);
                    }

                    intro.Finish();
                    CHECK(IsNear(GetPlace(ship.Hull), { 0.0f, 50.0f, 0.0f }));
                    CHECK(IsNear(GetPlace(sailor), { 4.0f, 50.0f, 0.0f }));
                    CHECK(IsNear(GetPlace(flag), { 7.0f, 7.0f, 0.0f }));
                }
            }
        }
    }

    TEST_CASE("Two that would carry each other are an error there too") {
        Ship ship;
        Entity raft = ship.Add({}, "Raft");
        raft.AddComponent<PathComponent>(s_Line);
        ship.Area->MoveAlong(ship.Hull, raft.GetComponent<PathComponent>().GetPath(), { .Speed = 1.0f });
        ship.Area->StartSequence().MoveAlong(raft, ship.GetPath(), { .Speed = 1.0f }).Do(ship.CountDone());
        ErrorLog errors;
        ship.Area->OnUpdateRuntime(Step);
        CHECK(errors.Errors.size() == 1);
        CHECK(ship.Done == 1);
    }

    TEST_CASE("Who is gone is named once, also when it goes on the way and with Repeat") {
        for (bool isOnTheWay : { false, true }) {
            Yard yard;
            Entity guard = yard.Add({}, "Guard");
            yard.Area->StartSequence().Together([&](Sequence& both) { both.MoveTo(guard, { 9.0f, 0.0f, 0.0f }, { .Speed = 1.0f }); }).Wait(Step).Repeat(Forever);
            if (isOnTheWay)
                yard.Area->OnUpdateRuntime(Step);

            WarningLog warnings;
            yard.Area->RemoveEntity(guard);
            for (int i = 0; i < 9; i++) {
                yard.Run(1);
                yard.Area->OnUpdateRuntime(Step);
            }

            REQUIRE(warnings.Warnings.size() == 1);
            CHECK(warnings.Warnings[0].find("MoveTo can't move Guard") != std::string::npos);
        }
    }

    TEST_CASE("Its OnDone can remove it, without a warning") {
        Yard yard;
        Entity guard = yard.Add({});
        yard.Area->StartSequence().MoveTo(guard, { 0.25f, 0.0f, 0.0f }, { .Speed = 2.0f, .OnDone = [&] { yard.Area->RemoveEntity(guard); } }).Do(yard.CountDone());
        WarningLog warnings;
        for (int i = 0; i < 3; i++) {
            yard.Area->OnUpdateRuntime(Step);
            yard.Run(1);
        }

        yard.Area->OnUpdateRuntime(Step);
        CHECK(yard.Done == 1);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A camera that a sequence moves doesn't follow meanwhile") {
        Yard yard;
        Entity hero = yard.Add({}), camera = yard.Add({});
        camera.AddComponent<CameraComponent>().Camera.SetViewportSize(100, 100);
        camera.AddComponent<CameraFollowComponent2D>(hero);
        yard.Area->StartSequence().MoveTo(camera, { 40.0f, 0.0f, 0.0f }, { .Speed = 80.0f });
        yard.Area->OnUpdateRuntime(0.0f);
        for (int i = 1; i <= 3; i++) {
            yard.Run(1);
            yard.Area->OnUpdateRuntime(Step);
            CHECK(GetPlace(camera).X == doctest::Approx(10.0f * (float)i));
        }
    }
}
