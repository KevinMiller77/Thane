#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "yard.h"

using namespace Thane;

namespace {
    const std::vector<Vec3f> s_Corner = { { 0.0f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f }, { 2.0f, 2.0f, 0.0f } };
    const std::vector<Vec3f> s_Square = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };
    const std::vector<Vec3f> s_Line = { { 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } };

    class Ghost : public NativeScript {
    protected:
        void OnDestroy() override {
            GetScene()->MoveAlong(GetScene()->FindEntity("Candle"), Path(s_Line), { .Speed = 1.0f, .OnPoint = [this](int point) { m_Point = point; } });
        }

    private:
        int m_Point = 0;
    };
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

    TEST_CASE("Beside the path it goes to the start first, at the same speed, and what pushes it off costs time") {
        Yard yard;
        Entity walker = yard.AddMover({ 0.0f, -1.0f, 0.0f });
        yard.Area->MoveAlong(walker, Path(s_Line), { .Speed = 4.0f });
        yard.Run(1);
        CHECK(IsNear(GetPlace(walker), { 0.0f, -0.5f, 0.0f }));
        yard.Run(2);
        CHECK(IsNear(GetPlace(walker), { 0.5f, 0.0f, 0.0f }));

        walker.GetComponent<TransformComponent>().Translation.Y = 0.75f;
        yard.Run(1);
        CHECK(IsNear(GetPlace(walker), { 0.5f, 0.25f, 0.0f }));
        yard.Run(1);
        CHECK(IsNear(GetPlace(walker), { 0.75f, 0.0f, 0.0f }));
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

    TEST_CASE("Blocked, with Seconds, it comes later and never hurries") {
        Yard yard;
        Entity walker = yard.AddMover({}), door = yard.AddWall({ 2.0f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        yard.Area->MoveAlong(walker, Path(s_Line), { .Seconds = 2.0f, .OnDone = yard.CountDone() });
        yard.Run(12);
        yard.Area->RemoveEntity(door);

        float before = GetPlace(walker).X;
        for (int i = 0; i < 12; i++) {
            yard.Run(1);
            CHECK(GetPlace(walker).X - before < 0.2501f);
            before = GetPlace(walker).X;
        }

        CHECK(yard.Done == 0);
        yard.Run(1);
        CHECK(yard.Done == 1);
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

    TEST_CASE("Finished before its first step, it ends round a closed path where it was nearest") {
        Yard yard;
        Entity piece = yard.Add({ 2.0f, -1.0f, 0.0f });
        TimeHandle move = yard.Area->MoveAlong(piece, Path({ {}, { 4.0f, 0.0f, 0.0f }, { 4.0f, 4.0f, 0.0f } }, { .IsClosed = true }), { .Speed = 1.0f, .StartsAt = Path::Nearest, .OnDone = yard.CountDone() });
        ErrorLog errors;
        move.Finish();
        CHECK(IsNear(GetPlace(piece), { 2.0f, 0.0f, 0.0f }));
        CHECK(yard.Done == 1);
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("Finish puts it at the end of the last way") {
        Yard yard;
        struct Case { std::vector<Vec3f> Points; bool IsClosed; int Times; bool GoesBack; Vec3f End; };
        for (const Case& one : { Case { s_Corner, false, 1, false, { 2.0f, 2.0f, 0.0f } }, Case { s_Corner, false, 2, true, {} }, Case { s_Corner, false, 3, true, { 2.0f, 2.0f, 0.0f } }, Case { s_Square, true, 2, false, { 0.5f, 0.0f, 0.0f } } }) {
            yard.Done = 0;
            Entity piece = yard.Add({});
            TimeHandle move = yard.Area->MoveAlong(piece, Path(one.Points, { .IsClosed = one.IsClosed }), { .Speed = 2.0f, .Times = one.Times, .GoesBack = one.GoesBack, .StartsAt = 0.5f, .OnDone = yard.CountDone() });
            yard.Run(3);
            move.Finish();
            CHECK(IsNear(GetPlace(piece), one.End));
            CHECK(yard.Done == 1);
        }
    }

    TEST_CASE("Speed and Seconds, neither, or what can't be is an error, and nothing moves") {
        Yard yard;
        Entity piece = yard.Add({});
        ErrorLog errors;
        const Path path(s_Line);
        for (const MoveAlongOptions& options : { MoveAlongOptions {}, MoveAlongOptions { .Speed = 1.0f, .Seconds = 1.0f }, MoveAlongOptions { .Speed = -1.0f }, MoveAlongOptions { .Seconds = -1.0f },
                 MoveAlongOptions { .Speed = 1.0f, .Times = 0 }, MoveAlongOptions { .Speed = 1.0f, .StartsAt = std::numeric_limits<float>::infinity() } })
            CHECK_FALSE(yard.Area->MoveAlong(piece, path, options).IsRunning());

        CHECK_FALSE(yard.Area->MoveAlong(piece, Path(), { .Speed = 1.0f }).IsRunning());
        CHECK(errors.Errors.size() == 7);
    }

    TEST_CASE("TurnsAlong looks along the path, and on the way back the other way") {
        Yard yard;
        Entity arrow = yard.Add({});
        yard.Area->MoveAlong(arrow, Path(s_Corner), { .Speed = 2.0f, .Times = 2, .GoesBack = true, .TurnsAlong = true });
        yard.Run(12);
        CHECK(arrow.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(MATH_PI * 0.5f));
        yard.Run(8);
        CHECK(arrow.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(-MATH_PI * 0.5f));
    }

    TEST_CASE("A path of one point is a place, and one that takes no time doesn't hang the game") {
        Yard yard;
        Entity piece = yard.Add({}), stays = yard.Add({});
        yard.Area->MoveAlong(piece, Path({ { 1.0f, 0.0f, 0.0f } }), { .Speed = 2.0f, .OnDone = yard.CountDone() });
        const TimeHandle forever = yard.Area->MoveAlong(stays, Path({ { 1.0f, 0.0f, 0.0f } }), { .Speed = 2.0f, .Times = Forever, .GoesBack = true });
        yard.Run(5);
        CHECK(yard.Done == 1);
        CHECK(IsNear(GetPlace(piece), { 1.0f, 0.0f, 0.0f }));
        CHECK(IsNear(GetPlace(stays), { 1.0f, 0.0f, 0.0f }));
        CHECK(forever.IsRunning());
    }

    TEST_CASE("OnPoint gets the number of each point that is passed, also several in one step, on the way back and round") {
        Yard yard;
        std::vector<int> passed;
        const auto note = [&](int point) { passed.push_back(point); };
        const auto run = [&](const Path& path, const MoveAlongOptions& options, int steps) {
            passed.clear();
            TimeHandle move = yard.Area->MoveAlong(yard.Add({}), path, options);
            yard.Run(steps);
            move.Stop();

            return passed;
        };

        using Points = std::vector<int>;
        const std::vector<Vec3f> dots = { {}, { 1.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.5f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } };
        CHECK(run(Path(dots), { .Speed = 16.0f, .OnPoint = note }, 1) == Points { 1, 2 });
        CHECK(run(Path(dots), { .Speed = 2.0f, .Times = 2, .GoesBack = true, .OnPoint = note }, 40) == Points { 1, 2, 3, 2, 1, 0 });
        CHECK(run(Path(dots, { .IsCurved = true }), { .Seconds = 1.0f, .Ease = Ease::OutBack, .OnPoint = note }, 10) == Points { 1, 2, 3 });
        CHECK(run(Path(s_Square, { .IsClosed = true }), { .Speed = 8.0f, .Times = 2, .StartsAt = 2.5f, .OnPoint = note }, 20) == Points { 3, 0, 1, 2, 3, 0, 1, 2 });
        CHECK(run(Path(s_Square, { .IsClosed = true }), { .Speed = 8.0f, .Times = 2, .GoesBack = true, .OnPoint = note }, 20) == Points { 1, 2, 3, 0, 3, 2, 1, 0 });
    }

    TEST_CASE("OnPoint comes before OnDone, waits until a blocked one is really there, and can stop it") {
        Yard yard;
        Entity walker = yard.AddMover({}), door = yard.AddWall({ 1.5f, 0.0f, 0.0f }, { 1.0f, 8.0f });
        std::string heard;
        TimeHandle move = yard.Area->MoveAlong(walker, Path(s_Corner), { .Speed = 4.0f, .OnPoint = [&](int point) { heard += std::to_string(point); }, .OnDone = [&] { heard += 'd'; } });
        yard.Run(12);
        CHECK(heard.empty());
        yard.Area->RemoveEntity(door);

        SUBCASE("It goes on") {
            yard.Run(12);
            CHECK(heard == "12d");
        }

        SUBCASE("Stopped") {
            move = yard.Area->MoveAlong(walker, Path(s_Corner), { .Speed = 100.0f, .OnPoint = [&](int point) { heard += std::to_string(point); move.Stop(); } });
            yard.Run(4);
            CHECK(heard == "1");
        }

        SUBCASE("Its entity is removed") {
            yard.Area->MoveAlong(walker, Path(s_Corner), { .Speed = 100.0f, .OnPoint = [&](int point) { heard += std::to_string(point); yard.Area->RemoveEntity(walker); }, .OnDone = [&] { heard += 'd'; } });
            yard.Run(4);
            CHECK(heard == "1");
        }
    }

    TEST_CASE("Finished on the way its progress is 1, and stopped it stays where it was") {
        Yard yard;
        for (bool finishes : { true, false }) {
            TimeHandle move = yard.Area->MoveAlong(yard.Add({}), Path(s_Line), { .Speed = 2.0f, .Times = 2, .GoesBack = true });
            yard.Run(8);
            finishes ? move.Finish() : move.Stop();
            CHECK(move.GetProgress() == doctest::Approx(finishes ? 1.0f : 0.25f));
        }
    }

    TEST_CASE("MoveTo with Seconds to where it stands already doesn't turn it") {
        Yard yard;
        Entity arrow = yard.Add({ 1.0f, 0.0f, 0.0f });
        yard.Area->MoveTo(arrow, { 0.995f, 0.0f, 0.0f }, { .Seconds = 0.5f, .TurnsAlong = true });
        yard.Run(4);
        CHECK(arrow.GetComponent<TransformComponent>().Rotation.Z == 0.0f);
    }

    TEST_CASE("An OnPoint that can't be called any more is an error, and nothing moves") {
        Yard yard;
        Entity candle = yard.Add({}, "Candle"), ghost = yard.Add({});
        ghost.AddComponent<NativeScriptComponent>().Bind<Ghost>();
        yard.Run(1);
        ErrorLog errors;
        yard.Area->RemoveEntity(ghost);
        yard.Run(1);
        CHECK(GetPlace(candle) == Vec3f());
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("OnPoint of MoveAlong") != std::string::npos);
    }

    TEST_CASE("Path::Nearest begins at the closest point") {
        Yard yard;
        Entity guard = yard.Add({ 1.5f, 1.0f, 0.0f });
        yard.Area->MoveAlong(guard, Path(s_Corner), { .Speed = 2.0f, .StartsAt = Path::Nearest, .OnDone = yard.CountDone() });
        yard.Run(2);
        CHECK(IsNear(GetPlace(guard), { 2.0f, 1.0f, 0.0f }));
        yard.Run(4);
        CHECK(yard.Done == 1);
    }

    TEST_CASE("MoveTo with Seconds goes from where it is, eased, and Finish knows where it stops") {
        for (int steps : { 0, 4 }) {
            Yard yard;
            Entity piece = yard.Add({ 1.0f, 0.0f, 7.0f });
            TimeHandle move = yard.Area->MoveTo(piece, { 6.0f, 0.0f, 0.0f }, { .Seconds = 1.0f, .Ease = Ease::InQuad, .StopsAt = 1.0f, .OnDone = yard.CountDone() });
            yard.Run(steps);
            CHECK(IsNear(GetPlace(piece), { steps ? 2.0f : 1.0f, 0.0f, 7.0f }));

            move.Finish();
            CHECK(IsNear(GetPlace(piece), { 5.0f, 0.0f, 7.0f }));
            CHECK(yard.Done == 1);
        }
    }
}

TEST_SUITE("Moves along a path of an entity") {
    TEST_CASE("Who walks on it goes with it, also when it turns, with a mover and without") {
        for (bool hasMover : { false, true }) {
            Ship ship;
            Entity sailor = hasMover ? ship.AddMover({}) : ship.Add({});
            ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f });
            for (int i = 1; i <= 4; i++) {
                ship.GetHullPlace().Y += 5.0f;
                ship.Run(1);
                CHECK(IsNear(GetPlace(sailor), { 0.25f * (float)i, 5.0f * (float)i, 0.0f }));
            }

            ship.Hull.GetComponent<TransformComponent>().Rotation.Z = MATH_PI * 0.5f;
            ship.Run(4);
            CHECK(IsNear(GetPlace(sailor), { 0.0f, 22.0f, 0.0f }));
        }
    }

    TEST_CASE("When the entity, its component or its points are gone, it stops, and OnBlocked says so") {
        for (int gone : { 0, 1, 2 }) {
            Ship ship;
            Entity sailor = ship.AddMover({});
            int blocked = 0;
            const TimeHandle move = ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f, .OnDone = ship.CountDone(), .OnBlocked = [&] { blocked++; } });
            ship.Run(4);
            if (gone == 0)
                ship.Area->RemoveEntity(ship.Hull);
            else if (gone == 1)
                ship.Hull.RemoveComponent<PathComponent>();
            else
                ship.Hull.GetComponent<PathComponent>() = Path();

            ship.Run(3);
            CHECK(blocked == 1);
            CHECK(ship.Done == 0);
            CHECK_FALSE(move.IsRunning());
            CHECK(IsNear(GetPlace(sailor), { 1.0f, 0.0f, 0.0f }));
            CHECK(GetVelocity(sailor) == Vec2f());
        }
    }

    TEST_CASE("A ship that is moved itself moves first, so nobody is a step behind, whoever started first") {
        for (bool hasMover : { false, true }) {
            Ship ship;
            if (hasMover)
                ship.Hull.AddComponent<MoverComponent2D>();

            Entity sailor = ship.Add({}), flag = ship.Add({});
            flag.SetParent(sailor);
            ship.Area->MoveTo(flag, { 0.0f, 100.0f, 0.0f }, { .Speed = 100.0f });
            ship.Area->MoveAlong(sailor, ship.GetPath(), { .Speed = 2.0f });
            ship.Area->MoveTo(ship.Hull, { 0.0f, 80.0f, 0.0f }, { .Speed = 8.0f });
            ship.Run(4);
            CHECK(IsNear(GetPlace(sailor), { 1.0f, 4.0f, 0.0f }));
            ship.Run(4);
            CHECK(IsNear(GetPlace(flag), { 0.0f, 100.0f, 0.0f }));
        }
    }

    TEST_CASE("Two that would carry each other are an error, and the first one goes on") {
        Ship ship;
        Entity raft = ship.Add({}, "Raft"), mast = ship.Add({}, "Mast");
        mast.SetParent(ship.Hull);
        raft.AddComponent<PathComponent>(Path(s_Line));
        mast.AddComponent<PathComponent>(Path(s_Line));
        ship.Area->MoveAlong(ship.Hull, raft.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f });
        for (Entity on : { ship.Hull, mast }) {
            ErrorLog log;
            CHECK_FALSE(ship.Area->MoveAlong(raft, on.GetComponent<PathComponent>().GetPath(), { .Speed = 1.0f }).IsRunning());
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Raft is to go along the path of " + on.GetName()) != std::string::npos);
        }

        ship.Run(4);
        CHECK(IsNear(GetPlace(raft), {}));
        CHECK(IsNear(GetPlace(ship.Hull), { 1.0f, 0.0f, 0.0f }));
    }

    TEST_CASE("Three ships that would carry each other in a circle are an error too") {
        Ship ship;
        Entity raft = ship.Add({}, "Raft"), boat = ship.Add({}, "Boat");
        for (Entity other : { raft, boat })
            other.AddComponent<PathComponent>(Path(s_Line));

        ErrorLog log;
        ship.Area->MoveAlong(ship.Hull, raft.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f });
        ship.Area->MoveAlong(raft, boat.GetComponent<PathComponent>().GetPath(), { .Speed = 2.0f });
        CHECK(log.Errors.empty());
        CHECK_FALSE(ship.Area->MoveAlong(boat, ship.GetPath(), { .Speed = 2.0f }).IsRunning());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Boat is to go along the path of Ship") != std::string::npos);
    }
}
