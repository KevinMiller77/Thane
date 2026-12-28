#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );
    Str( Talk  );
    Str( Walk  );
    Str( Bow   );
    Str( Ball  );

    constexpr float s_Step = 0.25f;
    constexpr uint32 s_MaxSteps = 5;

    using Heard = std::vector<std::string>;
    Heard s_Log;
    bool s_IsWalking = false;

    void LogStep(const std::string& name) {
        s_Log.push_back(name + (Actions::WasTriggered(Str::Talk) ? "!" : ""));
    }

    class Stepper : public NativeScript {
    protected:
        void OnFixedUpdate(float dt) override {
            CHECK(dt == s_Step);
            LogStep("scene");

            if (Actions::WasStarted(Str::Walk))
                s_IsWalking = true;
            if (Actions::WasStopped(Str::Walk) || Actions::WasCanceled(Str::Walk))
                s_IsWalking = false;

            if (Actions::WasStarted(Str::Bow))
                s_Log.push_back("bow started");
            if (Actions::WasStopped(Str::Bow))
                s_Log.push_back("bow stopped");
            if (Actions::WasCanceled(Str::Bow))
                s_Log.push_back("bow canceled");
        }
    };

    class Curtain : public SceneTransition {
    public:
        Curtain() {
            OutSeconds = InSeconds = s_Step;
            NewSceneRuns = false;
        }

        void Draw(float covered, const Vec2f& screenSize) override {}
    };

    class Listening : public AppState {
    public:
        Listening(ActionBlocks blocks) : AppState("Listening") { Blocks = blocks; }
        void OnFixedUpdate(float dt) override { LogStep("state"); }
    };

    class Menu : public AppState {
    public:
        Menu(const Ref<ActionSet>& set) : AppState("Menu") {
            PausesBelow = true;
            ActionSets = { set };
        }

        void OnUpdate(float ts) override {
            if (Actions::WasTriggered(Str::Talk))
                Close();
        }
    };

    void BuildScene(Scene& scene) {
        Entity ball = scene.CreateEntity(Str::Ball);
        ball.AddComponent<NativeScriptComponent>().Bind<Stepper>();
        ball.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Body });
        ball.AddComponent<MoverComponent2D>().Velocity = { 1.0f / s_Step, 0.0f };
    }

    Ref<ActionSet> CopySet(const Ref<ActionSet>& set) {
        Ref<ActionSet> copy = CreateRef<ActionSet>();
        for (const Action& action : set->GetActions())
            copy->Add(action);

        return copy;
    }

    struct Game {
        Game() {
            Set->Add({ Str::Talk, { KeyCode::E } });
            Set->Add({ Str::Bow, { KeyCode::Space } });
            Set->Add({ Str::Walk, ActionKind::Axis, { ActionInput::Axis(KeyCode::A, KeyCode::D) } });

            s_IsWalking = false;
            AppSteps::Reset();
            Actions::Reset();
            Actions::Push(Set);

            Scenes::Use({ { Str::Town, BuildScene }, { Str::House, BuildScene } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        Heard RunFrame(float ts) {
            s_Log.clear();
            RunAppFrame(ts, s_Step, s_MaxSteps, [this](float dt) {
                LogStep("layer");
                if (OnLayerStep)
                    OnLayerStep(dt);
            });

            return std::exchange(s_Log, {});
        }

        static void Tap() {
            Hold(KeyCode::E);
            LetGo(KeyCode::E);
        }

        static void Hold(KeyCode key) {
            KeyPressedEvent pressed((int)key, 0);
            Actions::OnEvent(pressed);
        }

        static void LetGo(KeyCode key) {
            KeyReleasedEvent released((int)key);
            Actions::OnEvent(released);
        }

        static float GetDrawnX(Scene& scene = *Scenes::GetCurrent()) {
            auto movers = scene.GetView<MoverComponent2D>();
            return Entity(movers.front(), &scene).GetDrawnTransform().Translation.X;
        }

        std::function<void(float dt)> OnLayerStep;
        Ref<ActionSet> Set = CreateRef<ActionSet>();
    };
}

TEST_SUITE("Scene steps") {
    TEST_CASE("Unless the game says otherwise, a frame is at most as long as all steps of physics") {
        ApplicationSpecification spec;
        CHECK(Application::LimitFrame(1.0f, spec) == doctest::Approx(5.0f / 60.0f));
        CHECK(Application::LimitFrame(0.02f, spec) == 0.02f);
        CHECK(Application::LimitFrame(-0.01f, spec) == 0.0f);

        spec.FixedStep = 1.0f / 120.0f;
        CHECK(Application::LimitFrame(1.0f, spec) == doctest::Approx(5.0f / 120.0f));

        spec = { .MaxFixedSteps = 10 };
        CHECK(Application::LimitFrame(0.125f, spec) == 0.125f);

        spec.LongestFrame = 0.05f;
        CHECK(Application::LimitFrame(1.0f, spec) == 0.05f);

        CHECK(Application::LimitFrame(1.0f, { .MaxFixedSteps = 0 }) == doctest::Approx(5.0f / 60.0f));
        CHECK(Application::LimitFrame(1.0f, { .FixedStep = 0.0f }) == doctest::Approx(5.0f / 60.0f));
        CHECK(Application::LimitFrame(1.0f, { .FixedStep = -1.0f }) == doctest::Approx(5.0f / 60.0f));
    }

    TEST_CASE("Numbers with which nothing would ever move are replaced by the usual ones") {
        const ApplicationSpecification usual;
        const ErrorLog errors;
        for (float wrong : { 0.0f, -1.0f, NAN, INFINITY })
            CHECK(Application::ReplaceWrongNumbers({ .FixedStep = wrong }).FixedStep == usual.FixedStep);
        CHECK_FALSE(Application::ReplaceWrongNumbers({ .LongestFrame = 0.0f }).LongestFrame);
        CHECK(errors.Errors.size() == 5);

        const ApplicationSpecification own = Application::ReplaceWrongNumbers({ .FixedStep = 0.01f, .MaxFixedSteps = 0, .LongestFrame = INFINITY });
        CHECK(own.FixedStep == 0.01f);
        CHECK(own.MaxFixedSteps == 0);
        CHECK(own.LongestFrame == INFINITY);
        CHECK(errors.Errors.size() == 5);
    }

    TEST_CASE("With MaxFixedSteps of 0 no step ever runs, and the timers go on") {
        const Game game;
        int rings = 0;
        Scenes::GetCurrent()->After(s_Step * 2.5f, [&] { rings++; });

        s_Log.clear();
        for (int i = 0; i < 4; i++)
            RunAppFrame(s_Step, s_Step, 0, [](float) { LogStep("layer"); });
        CHECK(s_Log.empty());
        CHECK(rings == 1);
    }

    TEST_CASE("In a frame with several steps, layers, scene and states take turns, and the first step has the press") {
        Game game;
        AppStates::Push(CreateRef<Listening>(ActionBlocks::Nothing));
        game.RunFrame(0.0f);

        Game::Tap();
        CHECK(game.RunFrame(s_Step * 2.0f) == Heard { "layer!", "scene!", "state!", "layer", "scene", "state" });
    }

    TEST_CASE("A press in a frame without a step is heard by the next step, however long it takes") {
        Game game;
        Game::Tap();
        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        CHECK(game.RunFrame(s_Step * 0.25f) == Heard { "layer!", "scene!" });
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });
    }

    TEST_CASE("A press that a state takes is heard by no later step") {
        Game game;
        Ref<Listening> talking = CreateRef<Listening>(ActionBlocks::Everything);
        AppStates::Push(talking);
        game.RunFrame(0.0f);

        Game::Tap();
        CHECK(game.RunFrame(s_Step * 0.5f).empty());
        AppStates::Pop(talking);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "state" });
        CHECK(game.RunFrame(s_Step * 0.5f) == Heard { "layer", "scene" });
    }

    TEST_CASE("A frame that takes very long has only so many steps") {
        Game game;
        CHECK(game.RunFrame(s_Step * 100.0f).size() == s_MaxSteps * 2);
        CHECK(game.RunFrame(0.0f).empty());
    }

    TEST_CASE("Between two steps the scene is drawn between two places") {
        Game game;
        game.RunFrame(s_Step);
        CHECK(Game::GetDrawnX() == doctest::Approx(0.0f));

        game.RunFrame(s_Step * 0.5f);
        CHECK(Scenes::GetCurrent()->GetFixedAlpha() == 0.5f);
        CHECK(Game::GetDrawnX() == doctest::Approx(0.5f));
    }

    TEST_CASE("After a pause the scene goes on between the same two steps, while the layers never stopped") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(game.Set);
        AppStates::Push(menu);
        game.RunFrame(s_Step * 1.5f);
        CHECK(Game::GetDrawnX() == doctest::Approx(0.5f));

        CHECK(game.RunFrame(s_Step) == Heard { "layer" });
        AppStates::Pop(menu);
        CHECK(game.RunFrame(s_Step * 0.5f) == Heard { "layer" });
        CHECK(Game::GetDrawnX() == doctest::Approx(0.5f));

        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        CHECK(Game::GetDrawnX() == doctest::Approx(0.75f));
        CHECK(game.RunFrame(s_Step * 0.25f) == Heard { "scene" });
        CHECK(AppSteps::GetAlpha() == 0.5f);
    }

    TEST_CASE("What is held when a pause begins ends for the scene, and begins again if it is still held") {
        for (float beforePause : { s_Step, s_Step * 0.5f }) {
            for (bool isLetGo : { true, false }) {
                for (bool hasMenuWalkToo : { true, false }) {
                    CAPTURE(beforePause);
                    CAPTURE(isLetGo);
                    CAPTURE(hasMenuWalkToo);

                    Game game;
                    Ref<Menu> menu = CreateRef<Menu>(hasMenuWalkToo ? CopySet(game.Set) : CreateRef<ActionSet>());
                    Game::Hold(KeyCode::D);
                    game.RunFrame(beforePause);
                    CHECK(s_IsWalking == (beforePause == s_Step));

                    AppStates::Push(menu);
                    game.RunFrame(0.0f);
                    game.RunFrame(s_Step);
                    if (isLetGo)
                        Game::LetGo(KeyCode::D);

                    game.RunFrame(s_Step);
                    AppStates::Pop(menu);
                    game.RunFrame(0.0f);
                    game.RunFrame(s_Step);
                    CHECK(s_IsWalking == !isLetGo);
                }
            }
        }
    }

    TEST_CASE("What a menu does with an action of the same name isn't the scene's") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(CopySet(game.Set));
        Game::Hold(KeyCode::Space);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow started" });

        AppStates::Push(menu);
        game.RunFrame(0.0f);
        Game::LetGo(KeyCode::Space);
        game.RunFrame(s_Step);
        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);

        SUBCASE("It ends in the menu") {
            Game::LetGo(KeyCode::Space);
            game.RunFrame(s_Step);
            AppStates::Pop(menu);
            game.RunFrame(0.0f);
        }

        SUBCASE("It ends with the menu") {
            AppStates::Pop(menu);
            game.RunFrame(0.0f);
        }

        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow canceled" });
        Game::LetGo(KeyCode::Space);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });
    }

    TEST_CASE("A menu gives the scene no end of something that it never started") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(CopySet(game.Set));
        AppStates::Push(menu);
        game.RunFrame(0.0f);

        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);
        AppStates::Pop(menu);
        game.RunFrame(0.0f);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });
    }

    TEST_CASE("Let go and pressed again in a pause that blocks nothing, it goes on") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(CreateRef<ActionSet>());
        menu->Blocks = ActionBlocks::Nothing;
        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);
        AppStates::Push(menu);
        game.RunFrame(0.0f);

        Game::LetGo(KeyCode::Space);
        game.RunFrame(s_Step);
        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);
        AppStates::Pop(menu);
        game.RunFrame(0.0f);
        CHECK(Actions::IsHeld(Str::Bow));
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });

        Game::LetGo(KeyCode::Space);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow stopped" });
    }

    TEST_CASE("Pressed in a pause that blocks nothing, the scene hears no end of it") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(CreateRef<ActionSet>());
        menu->Blocks = ActionBlocks::Nothing;
        AppStates::Push(menu);
        game.RunFrame(0.0f);

        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);
        AppStates::Pop(menu);
        game.RunFrame(0.0f);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });

        Game::LetGo(KeyCode::Space);
        CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene" });
    }

    TEST_CASE("The first frame after a pause can start and end something") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>(CreateRef<ActionSet>());

        SUBCASE("A tap has both") {
            AppStates::Push(menu);
            game.RunFrame(0.0f);
            AppStates::Pop(menu);
            game.RunFrame(0.0f);

            Game::Hold(KeyCode::Space);
            Game::LetGo(KeyCode::Space);
            CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow started", "bow stopped" });
        }

        SUBCASE("What was held all through the pause ends") {
            menu->Blocks = ActionBlocks::Nothing;
            Game::Hold(KeyCode::Space);
            game.RunFrame(s_Step);
            AppStates::Push(menu);
            game.RunFrame(0.0f);
            AppStates::Pop(menu);
            game.RunFrame(0.0f);

            Game::LetGo(KeyCode::Space);
            CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow stopped" });
        }
    }

    TEST_CASE("Two pauses without a step between them are like one") {
        for (bool isLetGo : { true, false }) {
            CAPTURE(isLetGo);

            Game game;
            Ref<Menu> menu = CreateRef<Menu>(CreateRef<ActionSet>());
            Game::Hold(KeyCode::D);
            Game::Hold(KeyCode::Space);
            game.RunFrame(s_Step);
            CHECK(s_IsWalking);

            for (int pause = 0; pause < 2; pause++) {
                AppStates::Push(menu);
                game.RunFrame(0.0f);
                game.RunFrame(0.0f);
                if (isLetGo && pause == 1)
                    Game::LetGo(KeyCode::D);

                AppStates::Pop(menu);
                game.RunFrame(0.0f);
                game.RunFrame(0.0f);
            }

            CHECK(game.RunFrame(s_Step) == Heard { "layer", "scene", "bow canceled" });
            CHECK(s_IsWalking == !isLetGo);
        }
    }

    TEST_CASE("Through a door with a key held, the new scene hears that it starts, and no end") {
        Game game;
        Game::Hold(KeyCode::D);
        game.RunFrame(s_Step);
        Scenes::Switch(Str::House);
        game.RunFrame(0.0f);
        CHECK(Scenes::GetCurrentName() == Str::House);

        s_IsWalking = false;
        game.RunFrame(s_Step);
        CHECK(s_IsWalking);

        Game::LetGo(KeyCode::D);
        game.RunFrame(s_Step);
        CHECK_FALSE(s_IsWalking);
    }

    TEST_CASE("A release is heard, also when the next press comes before the next step") {
        Game game;
        Game::Hold(KeyCode::Space);
        game.RunFrame(s_Step);

        Game::LetGo(KeyCode::Space);
        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        Game::Hold(KeyCode::Space);
        CHECK(game.RunFrame(s_Step * 0.25f).empty());
        CHECK(game.RunFrame(s_Step * 0.5f) == Heard { "layer", "scene", "bow started", "bow stopped" });
    }

    TEST_CASE("A scene that a layer runs itself is drawn between the steps of the layers") {
        Game game;
        Scene map { RenderPassSpecification() };
        BuildScene(map);
        map.OnPlay();
        game.OnLayerStep = [&](float dt) { map.OnFixedUpdateRuntime(dt); };

        game.RunFrame(s_Step * 1.5f);
        map.OnUpdateRuntime(s_Step * 1.5f);
        CHECK(Game::GetDrawnX(map) == doctest::Approx(0.5f));
        map.OnStop();
    }

    TEST_CASE("A new scene that waits for its transition counts from the end of it") {
        Game game;
        Scenes::Switch(Str::House, { .Transition = CreateRef<Curtain>() });
        while (Scenes::GetCurrentName() != Str::House)
            game.RunFrame(s_Step * 0.5f);

        while (Scenes::GetCurrent()->IsPaused())
            CHECK(game.RunFrame(s_Step * 0.5f).size() <= 1);

        CHECK(Game::GetDrawnX() == 0.0f);
        Heard first = game.RunFrame(s_Step * 0.5f);
        CHECK(std::count(first.begin(), first.end(), "scene") == 0);
        CHECK(Scenes::GetCurrent()->GetFixedAlpha() == 0.5f);

        Heard next = game.RunFrame(s_Step * 0.5f);
        CHECK(std::count(next.begin(), next.end(), "scene") == 1);
    }

    TEST_CASE("The scene doesn't hear the press that closes a menu") {
        Game game;
        AppStates::Push(CreateRef<Menu>(game.Set));
        game.RunFrame(0.0f);

        Game::Tap();
        CHECK(game.RunFrame(s_Step * 0.5f).empty());
        CHECK(AppStates::GetFromBottom().empty());
        CHECK(game.RunFrame(s_Step) == Heard { "layer!", "scene" });
    }

    TEST_CASE("A new scene counts from zero and doesn't hear a press from before it") {
        Game game;
        Game::Tap();
        Scenes::Switch(Str::House);
        CHECK(game.RunFrame(s_Step * 0.5f).empty());
        CHECK(Scenes::GetCurrentName() == Str::House);

        CHECK(game.RunFrame(s_Step * 0.5f) == Heard { "layer!" });
        CHECK(game.RunFrame(s_Step * 0.5f) == Heard { "scene" });
    }
}
