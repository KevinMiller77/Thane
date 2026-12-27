#include <doctest/doctest.h>

#include <cmath>
#include <functional>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town );

    constexpr float Step = 1.0f / 60.0f;
    constexpr float Degree = MATH_PI / 180.0f;

    struct Dial {
        float Angle = 0.0f;
        int Number = 0;
    };

    class Gate : public NativeScript {
    public:
        TimeHandle Open(Entity gate, float height) {
            return AnimateValue(gate, &TransformComponent::Translation, { 0.0f, height, 0.0f }, { .Seconds = 1.0f });
        }
    };

    class Menu : public AppState {
    public:
        TimeHandle Lift(Entity gate) { return AnimateValue(gate, &TransformComponent::Translation, { 0.0f, 2.0f, 0.0f }, { .Seconds = 1.0f }); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame(float ts) { RunAppFrame(ts, Step, 100, [](float dt) {}); }

        static Entity Add(const char* name) { return Scenes::GetCurrent()->CreateEntity(name); }
        static Entity AddBox(const char* name) {
            Entity box = Add(name);
            box.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Solid });

            return box;
        }
    };

    float GetHeight(Entity entity) {
        return entity.GetComponent<TransformComponent>().Translation.Y;
    }
}

TEST_SUITE("AnimateValue of each owner") {
    TEST_CASE("That of a script, a scene and a state follow their time and end with them, and the gate stays there") {
        Game game;
        Entity gate = Game::Add("Gate");
        TimeHandle animation;
        std::function<void()> end;

        SUBCASE("A script") {
            Entity guard = Game::Add("Guard");
            guard.AddComponent<NativeScriptComponent>().Bind<Gate>();
            Game::RunFrame(0.0f);
            animation = guard.GetScript<Gate>()->Open(gate, 2.0f);
            end = [=] { Scenes::GetCurrent()->RemoveEntity(guard); };
        }

        SUBCASE("A state") {
            Ref<Menu> menu = CreateRef<Menu>();
            AppStates::Push(menu);
            Game::RunFrame(0.0f);
            animation = menu->Lift(gate);
            end = [=] { AppStates::Pop(menu); };
        }

        SUBCASE("A scene") {
            animation = Scenes::GetCurrent()->AnimateValue(gate, &TransformComponent::Translation, { 0.0f, 2.0f, 0.0f }, { .Seconds = 1.0f });
            end = [&] { animation.Stop(); };
        }

        Game::RunFrame(0.5f);
        CHECK(GetHeight(gate) == 1.0f);
        end();
        Game::RunFrame(0.0f);
        CHECK_FALSE(animation.IsRunning());
        Game::RunFrame(0.5f);
        CHECK(GetHeight(gate) == 1.0f);
    }

    TEST_CASE("Two scripts that change one field don't fight, the later one has it") {
        Game game;
        Entity gate = Game::Add("Gate"), first = Game::Add("First"), second = Game::Add("Second");
        for (Entity guard : { first, second })
            guard.AddComponent<NativeScriptComponent>().Bind<Gate>();

        Game::RunFrame(0.0f);
        const TimeHandle up = first.GetScript<Gate>()->Open(gate, 2.0f);
        Game::RunFrame(0.5f);
        second.GetScript<Gate>()->Open(gate, 0.0f);
        CHECK_FALSE(up.IsRunning());
        Game::RunFrame(1.0f);
        CHECK(GetHeight(gate) == 0.0f);
    }

    TEST_CASE("With ShortestTurn it turns the short way and ends at the given angle") {
        Game game;
        Entity clock = Game::Add("Clock");
        Dial& dial = clock.AddComponent<Dial>();
        Vec3f& rotation = clock.GetComponent<TransformComponent>().Rotation;
        dial.Angle = 350.0f * Degree;
        rotation = { 0.0f, 10.0f * Degree, 350.0f * Degree };
        Scene& scene = *Scenes::GetCurrent();

        SUBCASE("The short way") {
            scene.AnimateValue(clock, &Dial::Angle, 10.0f * Degree, { .Seconds = 1.0f, .ShortestTurn = true });
            scene.AnimateValue(clock, &TransformComponent::Rotation, { 0.0f, 350.0f * Degree, 10.0f * Degree }, { .Seconds = 1.0f, .ShortestTurn = true });
            Game::RunFrame(0.5f);
            CHECK(dial.Angle == doctest::Approx(360.0f * Degree));
            CHECK(rotation.Y == doctest::Approx(0.0f));
            CHECK(rotation.Z == doctest::Approx(360.0f * Degree));
        }

        SUBCASE("The short way and back") {
            scene.AnimateValue(clock, &Dial::Angle, 10.0f * Degree, { .Seconds = 0.25f, .Times = 2, .GoesBack = true, .ShortestTurn = true });
            Game::RunFrame(0.375f);
            CHECK(dial.Angle == doctest::Approx(360.0f * Degree));
            Game::RunFrame(0.125f);
            CHECK(dial.Angle == doctest::Approx(350.0f * Degree));
            return;
        }

        SUBCASE("Without it the long way") {
            scene.AnimateValue(clock, &Dial::Angle, 10.0f * Degree, { .Seconds = 1.0f });
            Game::RunFrame(0.5f);
            CHECK(dial.Angle == doctest::Approx(180.0f * Degree));
        }

        Game::RunFrame(0.5f);
        CHECK(dial.Angle == 10.0f * Degree);
    }

    TEST_CASE("ShortestTurn for something else is an error, and it changes without") {
        Game game;
        Entity clock = Game::Add("Clock");
        clock.AddComponent<Dial>();
        ErrorLog errors;
        Scenes::GetCurrent()->AnimateValue(clock, &Dial::Number, 10, { .Seconds = 1.0f, .ShortestTurn = true });
        CHECK(errors.Errors.size() == 1);
        Game::RunFrame(1.0f);
        CHECK(clock.GetComponent<Dial>().Number == 10);
    }

    TEST_CASE("What has a mover can't be moved by it, but turned") {
        Game game;
        Entity hero = Game::AddBox("Hero");
        hero.AddComponent<MoverComponent2D>();
        ErrorLog errors;
        CHECK_FALSE(Scenes::GetCurrent()->AnimateValue(hero, &TransformComponent::Translation, { 5.0f, 0.0f, 0.0f }, { .Seconds = 1.0f }).IsRunning());
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Hero has a mover") != std::string::npos);
        CHECK(Scenes::GetCurrent()->AnimateValue(hero, &TransformComponent::Rotation, { 0.0f, 0.0f, 1.0f }, { .Seconds = 1.0f }).IsRunning());
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("One that gets a mover in the delay or on the way stops with the same error, without OnDone") {
        for (float delay : { 0.0f, 0.5f }) {
            CAPTURE(delay);
            Game game;
            Entity crate = Game::Add("Crate");
            bool isDone = false;
            const TimeHandle animation = Scenes::GetCurrent()->AnimateValue(crate, &TransformComponent::Translation, { 0.0f, 4.0f, 0.0f }, { .Seconds = 1.0f, .Delay = delay, .OnDone = [&] { isDone = true; } });
            Game::RunFrame(0.25f);
            const float height = GetHeight(crate);
            crate.AddComponent<MoverComponent2D>();

            ErrorLog errors;
            Game::RunFrame(0.5f);
            Game::RunFrame(1.0f);
            CHECK(errors.Errors.size() == 1);
            CHECK_FALSE(animation.IsRunning());
            CHECK_FALSE(isDone);
            CHECK(GetHeight(crate) == height);
        }
    }

    TEST_CASE("A lift with a collider and no mover takes it along without a warning, also the one of a child") {
        Game game;
        Entity lift = Game::AddBox("Lift"), rail = Game::AddBox("Rail");
        rail.SetParent(lift);
        WarningLog warnings;

        SUBCASE("By AnimateValue") {
            Scenes::GetCurrent()->AnimateValue(lift, &TransformComponent::Translation, { 0.0f, 9.0f, 0.0f }, { .Seconds = 3.0f });
            for (int i = 0; i < 200; i++)
                Game::RunFrame(Step);

            CHECK(warnings.Warnings.empty());
            CHECK(Scenes::GetCurrent()->GetPhysics().Overlap(CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.1f), { 0.0f, 9.0f }, {}).size() == 2);
        }

        SUBCASE("By a script every step, as before") {
            for (int i = 0; i < 200; i++) {
                lift.GetComponent<TransformComponent>().Translation.Y += 0.1f;
                Game::RunFrame(Step);
            }

            CHECK(warnings.Warnings.size() == 2);
        }
    }
}
