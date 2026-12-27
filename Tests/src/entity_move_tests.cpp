#include <doctest/doctest.h>

#include <cmath>
#include <limits>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"
#include "yard.h"

using namespace Thane;

namespace {
    class Monster : public NativeScript {
    public:
        bool WaitsForDone = true;

    protected:
        void OnDestroy() override {
            const std::function<void()> cry = [this] { WaitsForDone = !WaitsForDone; };
            GetScene()->MoveTo(GetScene()->FindEntity("Corpse"), { 9.0f, 0.0f, 0.0f }, { .Speed = 1.0f, .OnDone = WaitsForDone ? cry : nullptr, .OnBlocked = WaitsForDone ? nullptr : cry });
        }
    };
}

TEST_SUITE("Moves") {
    TEST_CASE("MoveTo goes straight there at its speed, and OnDone comes in the step that arrives") {
        Yard yard;
        for (bool hasMover : { false, true }) {
            yard.Done = 0;
            Entity piece = hasMover ? yard.AddMover({ 0.0f, 0.0f, 3.0f }) : yard.Add({ 0.0f, 0.0f, 3.0f });
            const TimeHandle move = yard.Area->MoveTo(piece, { 3.0f, 4.0f, 9.0f }, { .Speed = 4.0f, .OnDone = yard.CountDone() });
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
            if (hasMover)
                CHECK(GetVelocity(piece) == Vec2f());

            yard.Run(3);
            CHECK(yard.Done == 1);
            yard.Area->RemoveEntity(piece);
        }
    }

    TEST_CASE("StopsAt is how close is close enough, also if it is that close already") {
        Yard yard;
        Entity piece = yard.Add({ 0.0f, 0.0f, 0.0f });
        yard.Area->MoveTo(piece, { 2.0f, 0.0f, 0.0f }, { .Speed = 8.0f, .StopsAt = 0.5f, .OnDone = yard.CountDone() });
        yard.Run(2);
        CHECK(IsNear(GetPlace(piece), { 1.5f, 0.0f, 0.0f }));
        CHECK(yard.Done == 1);

        yard.Area->MoveTo(piece, { 2.0f, 0.0f, 0.0f }, { .Speed = 8.0f, .StopsAt = 1.0f, .OnDone = yard.CountDone() });
        yard.Run(1);
        CHECK(IsNear(GetPlace(piece), { 1.5f, 0.0f, 0.0f }));
        CHECK(yard.Done == 2);
    }

    TEST_CASE("A mover slides along a wall on its way, and nothing stops what has none") {
        Yard yard;
        yard.AddWall({ 2.0f, -1.0f, 0.0f }, { 1.0f, 3.0f });
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f }), cloud = yard.Add({ 0.0f, 0.0f, 0.0f });
        yard.Area->MoveTo(walker, { 4.0f, 4.0f, 0.0f }, { .Speed = 2.0f, .OnDone = yard.CountDone() });
        yard.Area->MoveTo(cloud, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f });
        yard.Run(16);
        CHECK(IsNear(GetPlace(cloud), { 4.0f, 0.0f, 0.0f }));
        CHECK(yard.Done == 0);
        CHECK(GetPlace(walker).X < 2.0f);

        yard.Run(20);
        CHECK(yard.Done == 1);
        CHECK(Vec3f::Magnitude(GetPlace(walker) - Vec3f(4.0f, 4.0f, 0.0f)) < 0.01f);
    }

    TEST_CASE("Stopped it stands still, and Finish puts it there") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        TimeHandle move = yard.Area->MoveTo(walker, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f, .StopsAt = 0.5f, .OnDone = yard.CountDone() });
        yard.Run(1);

        SUBCASE("Stop") {
            move.Stop();
            CHECK(GetVelocity(walker) == Vec2f());
            CHECK(move.GetProgress() == doctest::Approx(0.25f / 3.5f));
            yard.Run(2);
            CHECK(IsNear(GetPlace(walker), { 0.25f, 0.0f, 0.0f }));
            CHECK(yard.Done == 0);
        }

        SUBCASE("Stop for a push, also at the same speed") {
            for (float speed : { -8.0f, 2.0f }) {
                move = yard.Area->MoveTo(walker, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f });
                yard.Run(1);
                const float before = GetPlace(walker).X;
                move.Stop();
                walker.GetComponent<MoverComponent2D>().Velocity = { speed, 0.0f };
                yard.Run(1);
                CHECK(GetPlace(walker).X == doctest::Approx(before + speed * Step));
            }
            return;
        }

        SUBCASE("Finish") {
            move.Finish();
            CHECK(IsNear(GetPlace(walker), { 3.5f, 0.0f, 0.0f }));
            CHECK(yard.Done == 1);
        }

        CHECK(GetVelocity(walker) == Vec2f());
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

    TEST_CASE("Of a move and an AnimateValue of the place, the newest counts, and the other one ends without OnDone") {
        Yard yard;
        Entity lift = yard.Add({ 0.0f, 0.0f, 0.0f });
        const auto runFrames = [&](int frames) {
            for (int i = 0; i < frames; i++) {
                yard.Run(1);
                yard.Area->OnUpdateRuntime(Step);
            }
        };
        const auto animate = [&](float delay) {
            return yard.Area->AnimateValue(lift, &TransformComponent::Translation, { 0.0f, 4.0f, 0.0f }, { .Seconds = 1.0f, .Delay = delay, .OnDone = yard.CountDone() });
        };
        const auto move = [&] { return yard.Area->MoveTo(lift, { 4.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = yard.CountDone() }); };

        SUBCASE("The animation comes later") {
            const TimeHandle first = move();
            runFrames(4);
            const TimeHandle second = animate(0.0f);
            CHECK_FALSE(first.IsRunning());
            runFrames(4);
            CHECK(IsNear(GetPlace(lift), { 1.0f, 2.0f, 0.0f }));
            CHECK(second.IsRunning());
            CHECK(yard.Done == 0);
            runFrames(8);
            CHECK(IsNear(GetPlace(lift), { 0.0f, 4.0f, 0.0f }));
        }

        SUBCASE("The move comes later") {
            const TimeHandle first = animate(0.0f);
            runFrames(4);
            const TimeHandle second = move();
            CHECK_FALSE(first.IsRunning());
            CHECK(second.IsRunning());
            runFrames(1);
            CHECK(Vec3f::Magnitude(GetPlace(lift) - Vec3f(0.0f, 2.0f, 0.0f)) == doctest::Approx(0.5f));
            CHECK(yard.Done == 0);
            runFrames(16);
            CHECK(IsNear(GetPlace(lift), { 4.0f, 0.0f, 0.0f }));
        }

        SUBCASE("An animation with a delay takes over when that is over") {
            const TimeHandle first = move();
            animate(0.25f);
            runFrames(1);
            CHECK(first.IsRunning());
            runFrames(1);
            CHECK_FALSE(first.IsRunning());
            runFrames(8);
            CHECK(IsNear(GetPlace(lift), { 0.0f, 4.0f, 0.0f }));
        }

        CHECK(yard.Done == 1);
    }

    TEST_CASE("An AnimateValue of something else goes on beside a move, and so does one that a mover refuses") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        const TimeHandle turn = yard.Area->AnimateValue(walker, &TransformComponent::Rotation, { 0.0f, 0.0f, 1.0f }, { .Seconds = 9.0f });
        const TimeHandle walk = yard.Area->MoveTo(walker, { 4.0f, 0.0f, 0.0f }, { .Speed = 4.0f });
        ErrorLog errors;
        yard.Area->AnimateValue(walker, &TransformComponent::Translation, { 0.0f, 4.0f, 0.0f }, { .Seconds = 1.0f });
        CHECK(errors.Errors.size() == 1);
        yard.Run(1);
        CHECK(turn.IsRunning());
        CHECK(walk.IsRunning());
    }

    TEST_CASE("In a sequence, the step that is taken over ends, and the next one comes") {
        Yard yard;
        Entity lift = yard.Add({ 0.0f, 0.0f, 0.0f });
        yard.Area->StartSequence().MoveTo(lift, { 90.0f, 0.0f, 0.0f }, { .Speed = 1.0f }).Do(yard.CountDone());
        yard.Area->OnUpdateRuntime(0.0f);
        yard.Area->AnimateValue(lift, &TransformComponent::Translation, { 0.0f, 4.0f, 0.0f }, { .Seconds = 1.0f });
        yard.Area->OnUpdateRuntime(Step);
        CHECK(yard.Done == 1);
    }

    TEST_CASE("A child goes there in the world, whatever its parents do") {
        Yard yard;
        Entity parent = yard.Add({ 10.0f, 0.0f, 0.0f }), child = yard.Add({ 0.0f, 0.0f, 0.0f });
        child.SetParent(parent);
        child.GetComponent<TransformComponent>().InheritScale = true;
        parent.GetComponent<TransformComponent>().Rotation.Z = MATH_PI * 0.5f;
        parent.GetComponent<TransformComponent>().Scale = { 2.0f, 2.0f, 1.0f };

        yard.Area->MoveTo(child, { 10.0f, 4.0f, 0.0f }, { .Speed = 4.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(child), { 10.0f, 2.0f, 0.0f }));
        yard.Run(4);
        CHECK(IsNear(GetPlace(child), { 10.0f, 4.0f, 0.0f }));
        CHECK(IsNear(child.GetComponent<TransformComponent>().Translation, { 2.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("A mesh goes there in all three directions") {
        Yard yard;
        Entity ship = yard.Add({ 0.0f, 0.0f, 0.0f });
        ship.AddComponent<MeshComponent>();
        yard.Area->MoveTo(ship, { 0.0f, 3.0f, 4.0f }, { .Speed = 5.0f });
        yard.Run(4);
        CHECK(IsNear(GetPlace(ship), { 0.0f, 1.5f, 2.0f }));
    }

    TEST_CASE("It is drawn between two steps, as a mover is") {
        Yard yard;
        Entity cloud = yard.Add({ 0.0f, 0.0f, 0.0f });
        yard.Area->MoveTo(cloud, { 4.0f, 0.0f, 0.0f }, { .Speed = 2.0f });
        yard.Run(2);
        yard.Area->GetPhysics().BeginFrame(0.0f, 0.5f);
        CHECK(cloud.GetDrawnTransform().Translation.X == doctest::Approx(0.375f));
        CHECK(GetPlace(cloud).X == 0.5f);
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
        CHECK_FALSE(yard.Area->MoveTo(piece, goal, { .Speed = 1.0f, .StopsAt = -1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(piece, { notANumber, 0.0f, 0.0f }, { .Speed = 1.0f }).IsRunning());
        CHECK_FALSE(yard.Area->MoveTo(Entity(), goal, { .Speed = 1.0f }).IsRunning());
        CHECK(errors.Errors.size() == 6);
        yard.Run(1);
        CHECK(GetPlace(piece) == Vec3f());
    }

    TEST_CASE("TurnsAlong looks where it goes, with an offset, also for a child, and keeps it when it is there") {
        Yard yard;
        Entity parent = yard.Add({ 0.0f, 0.0f, 0.0f }), child = yard.Add({ 0.0f, 0.0f, 0.0f }), arrow = yard.Add({ 0.0f, 0.0f, 0.0f });
        child.SetParent(parent);
        parent.GetComponent<TransformComponent>().Rotation.Z = MATH_PI * 0.25f;
        for (Entity entity : { child, arrow })
            yard.Area->MoveTo(entity, { 0.0f, 1.0f, 0.0f }, { .Speed = 2.0f, .TurnsAlong = true, .TurnOffset = -MATH_PI * 0.25f });

        yard.Run(8);
        CHECK(arrow.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(MATH_PI * 0.25f));
        CHECK(child.GetWorldTransform().Rotation.Z == doctest::Approx(MATH_PI * 0.25f));
        CHECK(std::abs(child.GetComponent<TransformComponent>().Rotation.Z) < 0.0001f);
    }

    TEST_CASE("To the place where it stands already it doesn't turn, whatever a rounding or a wall has left") {
        Yard yard;
        Entity arrow = yard.Add({ 1.0f, 1.0f, 0.0f });
        yard.Area->MoveTo(arrow, { 0.995f, 1.0f, 0.0f }, { .Speed = 2.0f, .TurnsAlong = true, .OnDone = yard.CountDone() });
        yard.Run(1);
        CHECK(yard.Done == 1);
        CHECK(arrow.GetComponent<TransformComponent>().Rotation.Z == 0.0f);
    }

    TEST_CASE("A function that can't be called any more is an error, and nothing moves") {
        for (bool isDone : { true, false }) {
            Yard yard;
            Entity corpse = yard.Add({}, "Corpse"), monster = yard.Add({});
            monster.AddComponent<NativeScriptComponent>().Bind<Monster>();
            yard.Run(1);
            monster.GetScript<Monster>()->WaitsForDone = isDone;
            ErrorLog errors;
            yard.Area->RemoveEntity(monster);
            yard.Run(1);
            CHECK(GetPlace(corpse) == Vec3f());
            REQUIRE(errors.Errors.size() == 1);
            CHECK(errors.Errors[0].find(isDone ? "OnDone of MoveTo" : "OnBlocked of MoveTo") != std::string::npos);
        }
    }

    TEST_CASE("In 3D it looks there with its front") {
        Yard yard;
        Entity ship = yard.Add({ 0.0f, 0.0f, 0.0f });
        ship.AddComponent<MeshComponent>();
        for (const Vec3f& goal : { Vec3f(3.0f, 0.0f, 0.0f), Vec3f(3.0f, 4.0f, 5.0f), Vec3f(-2.0f, -1.0f, -4.0f) }) {
            const Vec3f way = goal - GetPlace(ship);
            yard.Area->MoveTo(ship, goal, { .Speed = 100.0f, .TurnsAlong = true });
            yard.Run(1);
            CHECK(IsNear(Quat(ship.GetComponent<TransformComponent>().Rotation).GetForwardVec(), Vec3f::Normalize(way)));
        }
    }

    TEST_CASE("Blocked, OnBlocked comes once, and it goes on as soon as the way is free. A second time it comes again") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f }), wall = yard.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        int blocked = 0;
        yard.Area->MoveTo(walker, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnDone = yard.CountDone(), .OnBlocked = [&] { blocked++; }, .BlockedAfter = 0.5f });
        yard.Run(5);
        CHECK(blocked == 0);
        yard.Run(1);
        CHECK(blocked == 1);
        yard.Run(20);
        CHECK(blocked == 1);

        wall.GetComponent<TransformComponent>().Translation.X = 5.0f;
        yard.Run(20);
        CHECK(blocked == 2);
        yard.Area->RemoveEntity(wall);
        yard.Run(20);
        CHECK(yard.Done == 1);
        CHECK(blocked == 2);
    }

    TEST_CASE("OnBlocked can stop it, and then it stands still") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        yard.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        TimeHandle move;
        move = yard.Area->MoveTo(walker, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f, .OnBlocked = [&] { move.Stop(); } });
        yard.Run(20);
        CHECK_FALSE(move.IsRunning());
        CHECK(GetVelocity(walker) == Vec2f());
    }

    TEST_CASE("A Velocity that a script sets meanwhile is overwritten, with one warning") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        walker.GetComponent<MoverComponent2D>().Velocity = { 0.0f, 7.0f };
        yard.Area->MoveTo(walker, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f });
        WarningLog warnings;
        yard.Run(2);
        CHECK(warnings.Warnings.empty());

        for (int i = 0; i < 3; i++) {
            walker.GetComponent<MoverComponent2D>().Velocity = { 0.0f, 7.0f };
            yard.Run(1);
        }
        CHECK(IsNear(GetPlace(walker), { 2.5f, 0.0f, 0.0f }));
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("Velocity of Walker while MoveTo moves it") != std::string::npos);
    }

    TEST_CASE("A mover can go and come back on the way, without a warning") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, 0.0f, 0.0f });
        yard.Area->MoveTo(walker, { 8.0f, 0.0f, 0.0f }, { .Speed = 4.0f });
        WarningLog warnings;
        yard.Run(2);
        walker.RemoveComponent<MoverComponent2D>();
        yard.Run(2);
        CHECK(IsNear(GetPlace(walker), { 2.0f, 0.0f, 0.0f }));
        walker.AddComponent<MoverComponent2D>();
        yard.Run(2);
        CHECK(IsNear(GetPlace(walker), { 3.0f, 0.0f, 0.0f }));
        CHECK(GetVelocity(walker).X == doctest::Approx(4.0f));
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("A camera that is moved doesn't follow meanwhile, and then goes on softly") {
        Yard yard;
        Entity hero = yard.Add({ 0.0f, 0.0f, 0.0f }), camera = yard.Add({ 0.0f, 0.0f, 0.0f });
        camera.AddComponent<CameraComponent>().Camera.SetViewportSize(100, 100);
        camera.AddComponent<CameraFollowComponent2D>(hero).Smoothing = 1.0f;
        yard.Area->OnUpdateRuntime(0.0f);

        yard.Area->MoveTo(camera, { 40.0f, 0.0f, 0.0f }, { .Speed = 80.0f });
        for (int i = 0; i < 3; i++) {
            yard.Run(1);
            hero.GetComponent<TransformComponent>().Translation.X -= 1.0f;
            yard.Area->OnUpdateRuntime(Step);
            CHECK(GetPlace(camera).X == doctest::Approx(10.0f * (float)(i + 1)));
        }

        yard.Run(1);
        CHECK(GetPlace(camera).X == doctest::Approx(40.0f));
        yard.Area->OnUpdateRuntime(1.0f);
        CHECK(GetPlace(camera).X == doctest::Approx(18.5f));
    }

    TEST_CASE("A camera follows while AnimateValue changes anything but its place") {
        Yard yard;
        Entity hero = yard.Add({ 10.0f, 0.0f, 0.0f }), camera = yard.Add({ 0.0f, 0.0f, 0.0f });
        camera.AddComponent<CameraComponent>().Camera.SetViewportSize(100, 100);
        camera.AddComponent<CameraFollowComponent2D>(hero);

        bool isMoved = false;
        SUBCASE("Its place") {
            isMoved = true;
            yard.Area->AnimateValue(camera, &TransformComponent::Translation, { -40.0f, 0.0f, 0.0f }, { .Seconds = 1.0f, .Ease = Ease::Linear });
        }
        SUBCASE("Its rotation") { yard.Area->AnimateValue(camera, &TransformComponent::Rotation, { 0.0f, 0.0f, 1.0f }, { .Seconds = 1.0f }); }

        yard.Area->OnUpdateRuntime(0.5f);
        CHECK(GetPlace(camera).X == doctest::Approx(isMoved ? -20.0f : 10.0f));
        yard.Area->OnUpdateRuntime(0.6f);
        CHECK(GetPlace(camera).X == doctest::Approx(10.0f));
    }
}
