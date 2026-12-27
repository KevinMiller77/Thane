#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );
    Str( Jump  );
    Str( Run   );

    constexpr float s_Step = 0.25f;
    constexpr uint32 s_MaxSteps = 5;

    struct Honk {};

    struct Seen {
        float Seconds = 0.0f;
        int Updates = 0;
        int Steps = 0;
        int Jumps = 0;
        int Honks = 0;
        int Notifies = 0;
    };

    Seen s_Seen;

    class Runner : public NativeScript {
    public:
        TimeHandle Slow(float speed, const SpeedOptions& options = {}) { return ChangeSpeed(speed, options); }

        std::function<void()> OnEachUpdate;
        std::function<void()> OnEachStep;

    protected:
        void OnCreate() override {
            Listen<Honk>([] { s_Seen.Honks++; });
        }

        void OnUpdate(float ts) override {
            s_Seen.Seconds += ts;
            s_Seen.Updates++;
            if (OnEachUpdate)
                OnEachUpdate();
        }

        void OnFixedUpdate(float dt) override {
            CHECK(dt == s_Step);
            s_Seen.Steps++;
            s_Seen.Jumps += Actions::WasTriggered(Str::Jump);
            if (OnEachStep)
                OnEachStep();
        }

        void OnNotify(const std::string& name) override { s_Seen.Notifies++; }
    };

    class Boss : public NativeScript {
    protected:
        void OnDestroy() override { ChangeSpeed(0.5f); }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { ChangeSpeed(0.5f); }
    };

    class Menu : public AppState {
    public:
        explicit Menu(bool pausesBelow) {
            PausesBelow = pausesBelow;
            Blocks = ActionBlocks::Nothing;
        }

        void OnUpdate(float ts) override { Seconds += ts; }

        float Seconds = 0.0f;
    };

    void BuildScene(Scene& scene) {
        Entity runner = scene.CreateEntity();
        runner.AddComponent<NativeScriptComponent>().Bind<Runner>();
        runner.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Body });
        runner.AddComponent<MoverComponent2D>().Velocity = { 1.0f / s_Step, 0.0f };
    }

    struct Game {
        Game() {
            Ref<ActionSet> set = CreateRef<ActionSet>();
            set->Add({ Str::Jump, { KeyCode::Space } });

            AppSteps::Reset();
            Actions::Reset();
            Actions::Push(set);
            Scenes::Use({ { Str::Town, BuildScene }, { Str::House, BuildScene } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
            s_Seen = {};
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame(float ts) { RunAppFrame(ts, s_Step, s_MaxSteps, [](float dt) {}); }

        static void SetSpace(bool isDown) {
            KeyPressedEvent pressed((int)KeyCode::Space, 0);
            KeyReleasedEvent released((int)KeyCode::Space);
            isDown ? Actions::OnEvent(pressed) : Actions::OnEvent(released);
        }

        static Scene& GetScene() { return *Scenes::GetCurrent(); }
        static Entity GetRunner() { return Entity(GetScene().GetView<MoverComponent2D>().front(), &GetScene()); }
        static float GetDrawnX() { return GetRunner().GetDrawnTransform().Translation.X; }
    };
}

TEST_SUITE("Scene speed") {
    TEST_CASE("Slow, scripts get less time, and there are fewer steps of the same length with drawing between them") {
        Game game;
        Game::GetScene().ChangeSpeed(0.5f);
        CHECK(Game::GetScene().GetSpeed() == 0.5f);

        Game::RunFrame(s_Step);
        CHECK(s_Seen.Seconds == s_Step * 0.5f);
        CHECK(s_Seen.Steps == 0);

        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == 1);
        CHECK(Game::GetDrawnX() == doctest::Approx(0.0f));

        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == 1);
        CHECK(Game::GetDrawnX() == doctest::Approx(0.5f));
        CHECK(Game::GetScene().GetSecondsPlayed() == s_Step * 1.5f);
    }

    TEST_CASE("Fast, there are more steps, up to the most in a frame") {
        Game game;
        Game::GetScene().ChangeSpeed(4.0f);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == 4);
        CHECK(s_Seen.Seconds == s_Step * 4.0f);

        s_Seen = {};
        Game::GetScene().ChangeSpeed(2.0f);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == s_MaxSteps);
        CHECK(s_Seen.Seconds == s_Step * 8.0f);
    }

    TEST_CASE("Too fast for the physics all the time is one warning with the number to raise, and long frames are none") {
        Game game;
        WarningLog warnings;
        TimeHandle fast = Game::GetScene().ChangeSpeed(4.0f);
        for (int i = 0; i < 20; i++) {
            Game::RunFrame(s_Step * 2.0f);
            Game::RunFrame(s_Step);
        }
        for (int i = 0; i < 20; i++)
            Game::RunFrame(s_Step * 100.0f);
        CHECK(warnings.Warnings.empty());

        fast.Stop();
        Game::GetScene().ChangeSpeed(5.25f);
        for (int i = 0; i < 40; i++)
            Game::RunFrame(s_Step);
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("MaxFixedSteps") != std::string::npos);
    }

    TEST_CASE("A speed that needs a part of a step more than fits now and then loses nothing") {
        Game game;
        Game::GetScene().ChangeSpeed(4.75f);
        for (int i = 0; i < 4; i++)
            Game::RunFrame(s_Step);

        CHECK(s_Seen.Steps == 19);
        CHECK(s_Seen.Seconds == s_Step * 19.0f);
    }

    TEST_CASE("The speed is the same for a whole frame, also when a step changes it") {
        Game game;
        Game::GetRunner().GetScript<Runner>()->OnEachStep = [] { Game::GetScene().ChangeSpeed(0.0f); };
        Game::RunFrame(s_Step * 2.0f);
        CHECK(Game::GetScene().GetSpeed() == 0.0f);
        CHECK(s_Seen.Steps == 2);
        CHECK(s_Seen.Seconds == s_Step * 2.0f);

        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == 2);
        CHECK(s_Seen.Seconds == s_Step * 2.0f);
    }

    TEST_CASE("In a scene that a layer runs itself, scripts get less time too, and one warning says that physics doesn't") {
        Game game;
        WarningLog warnings;
        Scene map { RenderPassSpecification() };
        BuildScene(map);
        map.OnPlay();
        map.OnFixedUpdateRuntime(s_Step);
        CHECK(warnings.Warnings.empty());

        map.ChangeSpeed(0.5f);
        for (int i = 0; i < 2; i++) {
            map.OnFixedUpdateRuntime(s_Step);
            map.OnUpdateRuntime(s_Step);
        }

        CHECK(s_Seen.Seconds == s_Step);
        CHECK(std::count_if(warnings.Warnings.begin(), warnings.Warnings.end(), [](const std::string& text) { return text.find("OnFixedUpdateRuntime") != std::string::npos; }) == 1);
        map.OnStop();
    }

    TEST_CASE("At 0 nothing moves, but events are heard and a script can end it") {
        Game game;
        TimeHandle freeze = Game::GetScene().ChangeSpeed(0.0f);
        for (int i = 0; i < 10; i++)
            Game::RunFrame(s_Step);

        CHECK(s_Seen.Steps == 0);
        CHECK(s_Seen.Seconds == 0.0f);
        CHECK(s_Seen.Updates == 10);
        CHECK(Game::GetScene().GetSecondsPlayed() == 0.0);

        Events::Send(Honk {});
        CHECK(s_Seen.Honks == 1);

        Game::GetRunner().GetScript<Runner>()->OnEachUpdate = [&] { freeze.Stop(); };
        Game::RunFrame(s_Step);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Steps == 1);
        CHECK(s_Seen.Seconds == s_Step);
    }

    TEST_CASE("Its seconds are the app's, so a freeze ends, and slow motion goes on after it") {
        Game game;
        Game::GetScene().ChangeSpeed(0.5f, { .Seconds = s_Step * 4.0f });
        Game::GetScene().ChangeSpeed(0.0f, { .Seconds = s_Step * 2.0f });
        CHECK(Game::GetScene().GetSpeed() == 0.0f);

        Game::RunFrame(s_Step);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Seconds == 0.0f);
        CHECK(Game::GetScene().GetSpeed() == 0.5f);

        Game::RunFrame(s_Step);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Seconds == s_Step);
        CHECK(Game::GetScene().GetSpeed() == 1.0f);
    }

    TEST_CASE("A press in a freeze or in a frame without a step counts right after it, once") {
        Game game;
        float speed = 0.0f;
        SUBCASE("Freeze") { speed = 0.0f; }
        SUBCASE("Slow motion") { speed = 0.125f; }

        TimeHandle slow = Game::GetScene().ChangeSpeed(speed);
        Game::SetSpace(true);
        Game::RunFrame(s_Step);
        Game::SetSpace(false);
        for (int i = 0; i < 4; i++)
            Game::RunFrame(s_Step);
        CHECK(s_Seen.Jumps == 0);

        slow.Stop();
        Game::RunFrame(s_Step);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Jumps == 1);
    }

    TEST_CASE("In a pause its seconds stand still too, so a freeze isn't over after it") {
        Game game;
        TimeHandle freeze = Game::GetScene().ChangeSpeed(0.0f, { .Seconds = s_Step * 2.0f });
        Game::RunFrame(s_Step);

        Ref<Menu> menu = CreateRef<Menu>(true);
        AppStates::Push(menu);
        Game::RunFrame(0.0f);
        for (int i = 0; i < 10; i++)
            Game::RunFrame(s_Step);
        CHECK(freeze.GetSecondsLeft() == s_Step);

        AppStates::Pop(menu);
        Game::RunFrame(0.0f);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Seconds == 0.0f);
        CHECK_FALSE(freeze.IsRunning());
    }

    TEST_CASE("States, transitions and how long a button is held don't get slower") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(false);
        AppStates::Push(menu);
        Game::GetScene().ChangeSpeed(0.0f);
        Game::SetSpace(true);
        Game::RunFrame(0.0f);

        Game::RunFrame(s_Step);
        Game::RunFrame(s_Step);
        CHECK(menu->Seconds == s_Step * 2.0f);
        CHECK(Actions::GetHeldTime(Str::Jump) == s_Step * 2.0f);

        Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        fade->OutSeconds = s_Step * 2.0f;
        Scenes::Switch(Str::House, { .Transition = fade });
        for (int i = 0; i < 3; i++)
            Game::RunFrame(s_Step);
        CHECK(Scenes::GetCurrentName() == Str::House);
    }

    TEST_CASE("What a script starts ends with the script, and what the scene starts doesn't") {
        Game game;
        TimeHandle own = Game::GetRunner().GetScript<Runner>()->Slow(0.5f);
        TimeHandle ofScene = Game::GetScene().ChangeSpeed(0.5f);
        CHECK(Game::GetScene().GetSpeed() == 0.25f);

        Game::GetScene().RemoveEntity(Game::GetRunner());
        CHECK_FALSE(own.IsRunning());
        CHECK(ofScene.IsRunning());
        CHECK(Game::GetScene().GetSpeed() == 0.5f);
    }

    TEST_CASE("A script that another one calls is the owner") {
        Game game;
        Entity caller = Game::GetScene().CreateEntity();
        caller.AddComponent<NativeScriptComponent>().Bind<Runner>();
        Game::RunFrame(0.0f);

        TimeHandle slow;
        caller.GetScript<Runner>()->OnEachUpdate = [&] {
            slow = Game::GetRunner().GetScript<Runner>()->Slow(0.5f);
            Game::GetScene().RemoveEntity(caller);
        };
        Game::RunFrame(0.0f);
        CHECK_FALSE(caller.IsValid());
        CHECK(slow.IsRunning());
    }

    TEST_CASE("The next scene starts at 1") {
        Game game;
        TimeHandle slow = Game::GetScene().ChangeSpeed(0.5f);
        Scenes::Switch(Str::House);
        Game::RunFrame(s_Step);
        CHECK(Scenes::GetCurrentName() == Str::House);
        CHECK(Game::GetScene().GetSpeed() == 1.0f);
        CHECK_FALSE(slow.IsRunning());
    }

    TEST_CASE("In a constructor there is no scene yet, so that is an error") {
        Game game;
        ErrorLog errors;
        Game::GetScene().CreateEntity().AddComponent<NativeScriptComponent>().Bind<TooEarly>();
        Game::RunFrame(0.0f);
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("TooEarly calls ChangeSpeed in its constructor") != std::string::npos);
        CHECK(errors.Errors[0].find("OnCreate") != std::string::npos);
        CHECK(Game::GetScene().GetSpeed() == 1.0f);
    }

    TEST_CASE("A script that removes itself has its speed until the end of the frame, and then it is an error to ask for one") {
        Game game;
        ErrorLog errors;
        Entity entity = Game::GetScene().CreateEntity("Bomb");
        entity.AddComponent<NativeScriptComponent>().Bind<Runner>();
        Game::RunFrame(0.0f);

        TimeHandle before, after;
        Runner* bomb = entity.GetScript<Runner>();
        bomb->OnEachUpdate = [&] {
            before = bomb->Slow(0.5f);
            CHECK(Game::GetScene().GetSpeed() == 0.5f);

            Game::GetScene().RemoveEntity(entity);
            after = bomb->Slow(0.25f);
        };
        Game::RunFrame(s_Step);
        CHECK_FALSE(before.IsRunning());
        CHECK_FALSE(after.IsRunning());
        CHECK(Game::GetScene().GetSpeed() == 1.0f);

        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Runner calls ChangeSpeed when it is already removed") != std::string::npos);
        CHECK(errors.Errors[0].find("GetScene()->ChangeSpeed") != std::string::npos);
    }

    TEST_CASE("In OnDestroy it is an error too, but not when the whole scene is left") {
        Game game;
        ErrorLog errors;
        Entity boss = Game::GetScene().CreateEntity("Dragon");
        boss.AddComponent<NativeScriptComponent>().Bind<Boss>();
        Game::RunFrame(0.0f);

        SUBCASE("Removed") {
            Game::GetScene().RemoveEntity(boss);
            REQUIRE(errors.Errors.size() == 1);
            CHECK(errors.Errors[0].find("Boss on Dragon calls ChangeSpeed") != std::string::npos);
        }

        SUBCASE("The scene is left") {
            Scenes::Switch(Str::House);
            Game::RunFrame(0.0f);
            CHECK(Scenes::GetCurrentName() == Str::House);
            CHECK(errors.Errors.empty());
        }
    }

    TEST_CASE("Animations and their notifies get slower") {
        Game game;
        const Ref<Texture2D> nothingToDraw;
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        for (int i = 0; i < 4; i++)
            flipbook->AddFrame(nothingToDraw);

        Ref<AnimSequence> run = CreateRef<AnimSequence>();
        run->SetFlipbook(flipbook);
        run->SetFramesPerSecond(1.0f / s_Step);
        run->AddNotify(1, Str::Run);

        Ref<AnimSet> set = CreateRef<AnimSet>();
        set->AddSequence(Str::Run, run);
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(set);
        machine->AddState(Str::Run, Str::Run);
        Game::GetRunner().AddComponent<SpriteRendererComponent>();
        Game::GetRunner().AddComponent<SpriteAnimatorComponent>(machine);

        Game::GetScene().ChangeSpeed(0.5f);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Notifies == 0);
        Game::RunFrame(s_Step);
        CHECK(s_Seen.Notifies == 1);
    }

    TEST_CASE("The camera's shake gets slower, and stands still at 0") {
        Game game;
        CameraComponent& camera = Game::GetScene().CreateEntity().AddComponent<CameraComponent>();
        CameraShake expected;
        camera.Shake.Start(1.0f, 10.0f, 3.0f);
        expected.Start(1.0f, 10.0f, 3.0f);

        Game::GetScene().ChangeSpeed(0.5f);
        Game::RunFrame(s_Step);
        expected.Update(s_Step * 0.5f);
        CHECK(camera.Shake.GetOffset() == expected.GetOffset());

        Game::GetScene().ChangeSpeed(0.0f);
        Game::RunFrame(s_Step);
        CHECK(camera.Shake.GetOffset() == expected.GetOffset());
    }
}
