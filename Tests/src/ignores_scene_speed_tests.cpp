#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Core/AppSteps.h>
#include <Scene/ComponentTypes.h>

#include "app_frame.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( Jump  );
    Str( Speed );

    constexpr float s_Step = 0.25f;
    constexpr uint32 s_MaxSteps = 5;

    class Walker : public NativeScript {
    public:
        TimeHandle Call(float seconds) { return After(seconds, [this] { Calls++; }); }
        void FreezeAndCall() { StartSequence().ChangeSpeed(0.0f).Wait(s_Step).Do([this] { Calls++; }); }
        void CallTwiceWhileFrozen() {
            StartSequence()
                .Together([](Sequence& all) { all.Wait(s_Step).ChangeSpeed(0.0f); })
                .Do([this] { Calls++; })
                .Repeat(2);
        }
        void Rest() { StopUpdates(); }
        void WakeUp() { StartUpdates(); }

        float Seconds = 0.0f;
        float StepSeconds = 0.0f;
        int Updates = 0;
        int Steps = 0;
        int Calls = 0;
        int Jumps = 0;
        int Contacts = 0;

    protected:
        void OnUpdate(float ts) override {
            Seconds += ts;
            Updates++;
        }

        void OnFixedUpdate(float dt) override {
            StepSeconds += dt;
            Steps++;
            Jumps += Actions::WasTriggered(Str::Jump);
        }

        void OnContactBegin(const Contact2D& contact) override { Contacts++; }
    };

    class Magician : public NativeScript {
    public:
        int Calls = 0;

    protected:
        void OnCreate() override { StartSequence().ChangeSpeed(0.0f).Wait(s_Step).Do([this] { Calls++; }); }
    };

    class Menu : public AppState {
    public:
        Menu() { PausesBelow = true; }
    };

    struct Game {
        Game() {
            Ref<ActionSet> set = CreateRef<ActionSet>();
            set->Add({ Str::Jump, { KeyCode::Space } });

            AppSteps::Reset();
            Actions::Reset();
            Actions::Push(set);
            Scenes::Use({ { Str::Town, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            Run(1, 0.0f);

            Hero = Add(0.0f);
            Hero.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
            Other = Add(9.0f);
            Run(1, 0.0f);
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void Run(int frames, float seconds = s_Step) {
            for (int i = 0; i < frames; i++)
                RunAppFrame(seconds, s_Step, s_MaxSteps, [](float dt) {});
        }

        static void PressSpace() {
            KeyPressedEvent pressed((int)KeyCode::Space, 0);
            KeyReleasedEvent released((int)KeyCode::Space);
            Actions::OnEvent(pressed);
            Run(1);
            Actions::OnEvent(released);
            Run(1);
        }

        static Scene& GetScene() { return *Scenes::GetCurrent(); }

        static Entity Add(float y) {
            Entity entity = GetScene().CreateEntity("Walker");
            entity.GetComponent<TransformComponent>().Translation.Y = y;
            entity.AddComponent<NativeScriptComponent>().Bind<Walker>();
            entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Body });
            entity.AddComponent<MoverComponent2D>().Velocity = { 1.0f / s_Step, 0.0f };

            return entity;
        }

        static float GetX(Entity entity) { return entity.GetWorldTransform().Translation.X; }

        Entity Hero, Other;
    };
}

TEST_SUITE("What ignores the speed of the scene") {
    TEST_CASE("In a slow scene it gets all of the time, and the others a smaller dt in each step") {
        Game game;
        Game::GetScene().ChangeSpeed(0.2f);
        const double played = Game::GetScene().GetSecondsPlayed();
        Game::Run(5);
        const auto hero = game.Hero.GetScript<Walker>(), other = game.Other.GetScript<Walker>();
        CHECK(hero->Seconds == s_Step * 5.0f);
        CHECK(hero->StepSeconds == s_Step * 5.0f);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(5.0f));

        CHECK(other->Steps == 5);
        CHECK(other->Seconds == doctest::Approx(s_Step));
        CHECK(other->StepSeconds == doctest::Approx(s_Step));
        CHECK(Game::GetX(game.Other) == doctest::Approx(1.0f));
        CHECK(Game::GetScene().GetSecondsPlayed() - played == doctest::Approx(s_Step));
    }

    TEST_CASE("At 0 it goes on, with its timers and moves, and the others are as in any freeze") {
        Game game;
        Entity ghost = Game::GetScene().CreateEntity(), rock = Game::GetScene().CreateEntity();
        ghost.SetParent(game.Hero);
        Game::GetScene().MoveTo(rock, { 0.0f, 50.0f, 0.0f }, { .Speed = 4.0f });
        Game::GetScene().ChangeSpeed(0.0f);
        const auto hero = game.Hero.GetScript<Walker>(), other = game.Other.GetScript<Walker>();
        hero->Call(s_Step * 2.0f);
        other->Call(s_Step * 2.0f);
        game.Hero.GetComponent<MoverComponent2D>().Velocity = {};
        Game::GetScene().MoveTo(game.Hero, { 3.0f, 0.0f, 0.0f }, { .Speed = 1.0f / s_Step });
        Game::Run(3);
        CHECK(hero->Calls == 1);
        CHECK(hero->Steps == 3);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(3.0f));
        CHECK(Game::GetX(ghost) == doctest::Approx(3.0f));

        CHECK(other->Calls == 0);
        CHECK(other->Steps == 0);
        CHECK(other->Seconds == 0.0f);
        CHECK(other->Updates == 4);
        CHECK(Game::GetX(game.Other) == 0.0f);
        CHECK(rock.GetWorldTransform().Translation.Y == 0.0f);
    }

    TEST_CASE("Beside it in a slow scene, all moves of the others are slow too") {
        Game game;
        Entity straight = Game::GetScene().CreateEntity(), along = Game::GetScene().CreateEntity(), hunter = Game::GetScene().CreateEntity();
        const Vec3f goal = { 90.0f, 0.0f, 0.0f };
        Entity prey = Game::GetScene().CreateEntity();
        prey.GetComponent<TransformComponent>().Translation = goal;
        Game::GetScene().MoveTo(straight, goal, { .Speed = 4.0f });
        Game::GetScene().MoveAlong(along, Path({ {}, goal }), { .Speed = 4.0f });
        Game::GetScene().Follow(hunter, prey, { .Speed = 4.0f });
        Game::GetScene().ChangeSpeed(0.2f);
        Game::Run(5);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(5.0f));
        for (Entity slow : { straight, along, hunter })
            CHECK(Game::GetX(slow) == doctest::Approx(1.0f));
    }

    TEST_CASE("A camera that ignores a freeze still follows and shakes") {
        Game game;
        Entity camera = Game::GetScene().CreateEntity(), still = Game::GetScene().CreateEntity();
        CameraShake expected;
        expected.Start(1.0f, 10.0f, 9.0f);
        for (Entity one : { camera, still }) {
            one.AddComponent<CameraComponent>().Camera.SetViewportSize(100, 100);
            one.GetComponent<CameraComponent>().Shake.Start(1.0f, 10.0f, 9.0f);
            one.AddComponent<CameraFollowComponent2D>(game.Hero).Smoothing = s_Step;
        }

        camera.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        const Vec2f before = still.GetComponent<CameraComponent>().Shake.GetOffset();
        Game::GetScene().ChangeSpeed(0.0f);
        Game::Run(3);
        for (int i = 0; i < 3; i++)
            expected.Update(s_Step);

        CHECK(Game::GetX(camera) > 1.0f);
        CHECK(Game::GetX(still) == 0.0f);
        CHECK(camera.GetComponent<CameraComponent>().Shake.GetOffset() == expected.GetOffset());
        CHECK(still.GetComponent<CameraComponent>().Shake.GetOffset() == before);
    }

    TEST_CASE("In a scene whose steps come from a layer, the physics of all of them has the steps of the layer") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->OnPlay();
        Entity hero = scene->CreateEntity(), other = scene->CreateEntity();
        hero.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        for (Entity mover : { hero, other })
            mover.AddComponent<MoverComponent2D>().Velocity = { 1.0f / s_Step, 0.0f };

        scene->ChangeSpeed(0.5f);
        scene->OnUpdateRuntime(s_Step);
        for (int i = 0; i < 2; i++) {
            scene->OnFixedUpdateRuntime(s_Step);
            scene->OnUpdateRuntime(s_Step);
        }

        CHECK(Game::GetX(hero) == doctest::Approx(2.0f));
        CHECK(Game::GetX(other) == doctest::Approx(2.0f));
    }

    TEST_CASE("Its own speed and that of a parent still count") {
        Game game;
        game.Hero.GetComponent<SpeedComponent>().Speed = 2.0f;
        Entity parent = Game::GetScene().CreateEntity(), child = Game::Add(20.0f);
        parent.AddComponent<SpeedComponent>(0.5f);
        child.SetParent(parent);
        child.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        Game::GetScene().ChangeSpeed(0.25f);
        Game::Run(2);
        CHECK(game.Hero.GetScript<Walker>()->Seconds == s_Step * 4.0f);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(4.0f));
        CHECK(child.GetScript<Walker>()->Seconds == s_Step);
        CHECK(child.GetScript<Walker>()->StepSeconds == s_Step);
    }

    TEST_CASE("In a fast scene there are more steps, and it gets less time in each") {
        Game game;
        Game::GetScene().ChangeSpeed(2.0f);
        Game::Run(2);
        CHECK(game.Hero.GetScript<Walker>()->Steps == 4);
        CHECK(game.Hero.GetScript<Walker>()->StepSeconds == s_Step * 2.0f);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(2.0f));
        CHECK(game.Other.GetScript<Walker>()->StepSeconds == s_Step * 4.0f);
        CHECK(Game::GetX(game.Other) == doctest::Approx(4.0f));
    }

    TEST_CASE("It hears a press at once, and what stands still hears it in its next step, once") {
        for (bool isSceneFrozen : { true, false }) {
            Game game;
            TimeHandle freeze;
            if (isSceneFrozen)
                freeze = Game::GetScene().ChangeSpeed(0.0f);
            else
                game.Other.AddComponent<SpeedComponent>(0.0f);

            const auto hero = game.Hero.GetScript<Walker>(), other = game.Other.GetScript<Walker>();
            Game::PressSpace();
            Game::Run(3);
            CHECK(hero->Jumps == 1);
            CHECK(other->Jumps == 0);

            freeze.Stop();
            if (!isSceneFrozen)
                game.Other.RemoveComponent<SpeedComponent>();

            Game::Run(3);
            CHECK(hero->Jumps == 1);
            CHECK(other->Jumps == 1);
        }
    }

    TEST_CASE("What stops its updates while it stands still doesn't hear an old press later") {
        Game game;
        TimeHandle freeze = Game::GetScene().ChangeSpeed(0.0f);
        Game::PressSpace();
        const auto other = game.Other.GetScript<Walker>();
        other->Rest();
        freeze.Stop();
        Game::Run(1);
        other->WakeUp();
        Game::Run(2);
        CHECK(other->Steps == 2);
        CHECK(other->Jumps == 0);
    }

    TEST_CASE("A pause stops it too") {
        Game game;
        AppStates::Push(CreateRef<Menu>());
        Game::Run(1, 0.0f);
        const int updates = game.Hero.GetScript<Walker>()->Updates;
        Game::Run(3);
        CHECK(game.Hero.GetScript<Walker>()->Updates == updates);
        CHECK(game.Hero.GetScript<Walker>()->Steps == 0);
        CHECK(Game::GetX(game.Hero) == 0.0f);
    }

    TEST_CASE("It bumps into something slow and into something frozen") {
        for (float speed : { 0.2f, 0.0f }) {
            Game game;
            game.Other.GetComponent<TransformComponent>().Translation = { 4.0f, 0.0f, 0.0f };
            game.Other.GetComponent<MoverComponent2D>().Velocity = {};
            Game::GetScene().ChangeSpeed(speed);
            Game::Run(8);
            CHECK(Game::GetX(game.Hero) == doctest::Approx(3.0f).epsilon(0.02));
            CHECK(Game::GetX(game.Other) == 4.0f);
            CHECK(game.Hero.GetScript<Walker>()->Contacts == 1);
            CHECK(game.Other.GetScript<Walker>()->Contacts == 1);
        }
    }

    TEST_CASE("Switched on in a freeze it goes on from the next frame, and switched off it stands still again") {
        Game game;
        game.Hero.GetComponent<SpeedComponent>().IgnoresSceneSpeed = false;
        Game::GetScene().ChangeSpeed(0.0f);
        Game::Run(2);
        CHECK(Game::GetX(game.Hero) == 0.0f);
        game.Hero.GetComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        Game::Run(2);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(2.0f));
        game.Hero.GetComponent<SpeedComponent>().IgnoresSceneSpeed = false;
        Game::Run(2);
        CHECK(Game::GetX(game.Hero) == doctest::Approx(2.0f));
    }

    TEST_CASE("Its sequence goes on after it has frozen the scene, without a warning") {
        Game game;
        WarningLog warnings;
        game.Hero.GetScript<Walker>()->FreezeAndCall();
        Game::Run(4);
        CHECK(game.Hero.GetScript<Walker>()->Calls == 1);

        game.Hero.GetScript<Walker>()->CallTwiceWhileFrozen();
        Game::Run(4);
        CHECK(game.Hero.GetScript<Walker>()->Calls == 3);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("Started in OnCreate, that sequence goes on without a warning too") {
        for (bool isOnParent : { false, true }) {
            const Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
            Entity magician = scene->CreateEntity(), parent = scene->CreateEntity();
            magician.SetParent(parent);
            (isOnParent ? parent : magician).AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
            magician.AddComponent<NativeScriptComponent>().Bind<Magician>();

            WarningLog warnings;
            scene->OnPlay();
            CHECK(warnings.Warnings.empty());
            for (int i = 0; i < 4; i++)
                scene->OnUpdateRuntime(s_Step);

            CHECK(magician.GetScript<Magician>()->Calls == 1);
        }
    }

    TEST_CASE("The switch is saved") {
        Game game;
        ComponentTypes::RegisterEngineTypes();
        const ComponentType* type = ComponentTypes::Find(Str::Speed);
        REQUIRE(type);

        YAML::Node data;
        type->Save(game.Hero, data);
        game.Other.AddComponent<SpeedComponent>();
        type->Load(game.Other, data);
        CHECK(game.Other.GetComponent<SpeedComponent>().IgnoresSceneSpeed);
    }

    TEST_CASE("In a scene file written by hand, what isn't there is as usual") {
        ComponentTypes::RegisterEngineTypes();
        const Ref<Scene> scene = SceneSerializer::Deserialize(YAML::Load(R"(
Entities:
  - Name: Snail
    Components:
      Speed: { Speed: 0.25 }
  - Name: Hero
    Components:
      Speed: { IgnoresSceneSpeed: true }
)"));
        REQUIRE(scene);
        const SpeedComponent& snail = scene->FindEntity("Snail").GetComponent<SpeedComponent>(), &hero = scene->FindEntity("Hero").GetComponent<SpeedComponent>();
        CHECK(snail.Speed == 0.25f);
        CHECK_FALSE(snail.IgnoresSceneSpeed);
        CHECK(hero.Speed == 1.0f);
        CHECK(hero.IgnoresSceneSpeed);
    }
}
