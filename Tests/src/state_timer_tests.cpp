#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <utility>

#include <Thane.h>
#include <Core/AppSteps.h>
#include <Core/LayerStack.h>

#include "app_frame.h"
#include "error_log.h"

using namespace Thane;

namespace {
    Str( Town );

    std::string s_Heard;

    struct BellRung {};

    std::function<void()> Note(char letter) {
        return [letter] { s_Heard += letter; };
    }

    class Menu : public AppState {
    public:
        explicit Menu(bool pausesBelow = false) : AppState("Menu") { PausesBelow = pausesBelow; }

        TimeHandle Wait(float seconds, const std::function<void()>& function, const AfterOptions& options = {}) { return After(seconds, function, options); }
        TimeHandle Repeat(float seconds, const std::function<void()>& function, const EveryOptions& options = {}) { return Every(seconds, function, options); }
        Sequence Start() { return StartSequence(); }

        std::function<void()> OnStart, OnEnd, OnStep, OnFrame;

        void OnAttach() override { Run(OnStart); }
        void OnDetach() override { Run(OnEnd); }
        void OnFixedUpdate(float dt) override { Run(OnStep); }
        void OnUpdate(float ts) override {
            s_Heard += 'u';
            Run(OnFrame);
        }

    private:
        static void Run(const std::function<void()>& function) {
            if (function)
                function();
        }
    };

    class Opener : public NativeScript {
    public:
        Ref<Menu> Opened;

    protected:
        void OnUpdate(float ts) override {
            if (!Opened)
                return;

            Opened->Wait(1.0f, Note('m'));
            GetScene()->RemoveEntity(GetEntity());
        }
    };

    std::string RunFrame(float ts) {
        s_Heard.clear();
        RunAppFrame(ts, 0.25f, 10, [](float dt) {});

        return s_Heard;
    }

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

        static Ref<Menu> Push(bool pausesBelow = false) {
            Ref<Menu> menu = CreateRef<Menu>(pausesBelow);
            AppStates::Push(menu);
            RunFrame(0.0f);

            return menu;
        }
    };
}

TEST_SUITE("State timers") {
    TEST_CASE("They follow the app's time and come right before the state's OnUpdate") {
        Game game;
        Ref<Menu> menu = Game::Push();
        Scenes::GetCurrent()->ChangeSpeed(0.0f);
        menu->Wait(1.0f, Note('a'));
        menu->Repeat(0.5f, Note('r'), { .Times = 3 });
        CHECK(RunFrame(0.5f) == "ru");
        CHECK(RunFrame(1.0f) == "arru");
    }

    TEST_CASE("Under a state that pauses they stand still, but for those with the app's time") {
        Game game;
        Ref<Menu> below = Game::Push();
        TimeHandle wait = below->Wait(1.0f, Note('s'));
        below->Wait(1.0f, Note('a'), { .UsesAppTime = true });
        Ref<Menu> pause = Game::Push(true);
        pause->Wait(1.0f, Note('p'));
        CHECK(RunFrame(1.0f) == "apu");
        CHECK(wait.GetSecondsLeft() == 1.0f);

        AppStates::Pop(pause);
        RunFrame(0.0f);
        CHECK(RunFrame(1.0f) == "su");
    }

    TEST_CASE("They end quietly when the state is popped, and one can close its own") {
        Game game;
        Ref<Menu> menu = Game::Push();
        TimeHandle wait = menu->Wait(2.0f, Note('w'));
        menu->Wait(1.0f, [&] { menu->Close(); });
        CHECK(RunFrame(1.0f) == "u");
        CHECK_FALSE(wait.IsRunning());
        CHECK(RunFrame(5.0f).empty());
    }

    TEST_CASE("What starts in OnAttach or in a step doesn't count the frame that ends or runs there") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        menu->OnStart = [&] {
            menu->Wait(0.25f, Note('a'));
            menu->Wait(0.0f, Note('0'));
        };
        AppStates::Push(menu);
        CHECK(RunFrame(0.0f).empty());
        CHECK(RunFrame(0.25f) == "0u");

        TimeHandle inStep;
        menu->OnStep = [&] { inStep = menu->Wait(0.25f, [] {}); };
        CHECK(RunFrame(0.25f) == "au");
        CHECK(inStep.GetSecondsLeft() == 0.25f);
    }

    TEST_CASE("Before the state is on, or once it is popped, it is an error") {
        Game game;
        ErrorLog errors;
        Ref<Menu> menu = CreateRef<Menu>();
        menu->Wait(0.0f, Note('a'));
        menu->OnEnd = [&] { menu->Repeat(1.0f, Note('a')); };
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Menu calls After before it is on") != std::string::npos);
        CHECK(errors.Errors[0].find("OnAttach") != std::string::npos);

        AppStates::Push(menu);
        RunFrame(0.0f);
        AppStates::Pop(menu);
        RunFrame(0.0f);
        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[1].find("Menu calls Every when it is already popped") != std::string::npos);
        CHECK(RunFrame(1.0f).empty());
    }

    TEST_CASE("A state that a script calls starts its own, so they go on when the script is gone") {
        Game game;
        Ref<Menu> menu = Game::Push();
        Entity opener = Scenes::GetCurrent()->CreateEntity();
        opener.AddComponent<NativeScriptComponent>().Bind<Opener>();
        RunFrame(0.0f);
        opener.GetScript<Opener>()->Opened = menu;
        RunFrame(0.75f);
        CHECK_FALSE(opener.IsValid());
        CHECK(RunFrame(0.75f) == "u");
        CHECK(RunFrame(0.25f) == "mu");
    }

    TEST_CASE("A layer can be popped wherever one runs, and those around it go on") {
        const auto run = [](LayerStack& stack) {
            s_Heard.clear();
            stack.RunFixedUpdate(1.0f);
            stack.RunUpdate(1.0f);

            return s_Heard;
        };

        const auto check = [&](bool isOverlay, const std::string& heard, const std::function<void(Menu& below, Menu& popped, const std::function<void()>& pop)>& arrange) {
            LayerStack stack;
            Ref<Menu> below = CreateRef<Menu>(), popped = CreateRef<Menu>(), above = CreateRef<Menu>();
            stack.PushLayer(below);
            isOverlay ? stack.PushOverlay(popped) : stack.PushLayer(popped);
            stack.PushOverlay(above);
            above->OnStep = Note('s');
            above->Repeat(1.0f, Note('t'));

            TimeHandle wait = popped->Wait(2.0f, Note('w'));
            arrange(*below, *popped, [&] {
                s_Heard += 'p';
                isOverlay ? stack.PopOverlay(popped) : stack.PopLayer(popped);
            });

            CHECK(run(stack) == heard);
            CHECK_FALSE(wait.IsRunning());
            CHECK(stack.GetSize() == 2);

            below->OnStep = nullptr;
            CHECK(run(stack) == "sutu");
        };

        for (bool isOverlay : { false, true }) {
            check(isOverlay, "suptu", [](Menu& below, Menu& popped, const auto& pop) { popped.Repeat(1.0f, pop); });
            check(isOverlay, "suuptu", [](Menu& below, Menu& popped, const auto& pop) { popped.OnFrame = pop; });
            check(isOverlay, "psutu", [](Menu& below, Menu& popped, const auto& pop) { popped.OnStep = pop; });
            check(isOverlay, "psutu", [](Menu& below, Menu& popped, const auto& pop) {
                popped.OnStep = Note('x');
                below.OnStep = pop;
            });
        }
    }

    TEST_CASE("A layer is told when a frame starts, so what its physics step ends leaves nothing of that frame") {
        for (bool isInStep : { true, false }) {
            CAPTURE(isInStep);
            LayerStack stack;
            Ref<Menu> layer = CreateRef<Menu>();
            stack.PushLayer(layer);
            bool isDone = false;
            layer->Start().UntilEvent<BellRung>().Wait(0.5f).Do([&] { isDone = true; });

            const auto runFrame = [&](float seconds) {
                stack.StartFrame();
                stack.RunFixedUpdate(seconds);
                stack.RunUpdate(seconds);
            };
            runFrame(0.25f);

            if (isInStep)
                layer->OnStep = [] { Events::Send(BellRung()); };
            else
                Events::Send(BellRung());
            runFrame(1.0f);
            CHECK(isDone == !isInStep);

            layer->OnStep = nullptr;
            runFrame(0.5f);
            CHECK(isDone);
        }
    }

    TEST_CASE("A layer that is pushed while others run starts with the next step or update, and each of them runs once") {
        for (bool isInStep : { false, true }) {
            LayerStack stack;
            Ref<Menu> below = CreateRef<Menu>(), pushed = CreateRef<Menu>(), above = CreateRef<Menu>();
            stack.PushLayer(below);
            stack.PushOverlay(above);
            above->OnStep = Note('s');
            above->OnFrame = Note('a');
            pushed->OnStep = Note('n');
            pushed->OnFrame = Note('m');

            bool hasPushed = false;
            (isInStep ? below->OnStep : below->OnFrame) = [&] {
                if (!std::exchange(hasPushed, true))
                    stack.PushLayer(pushed);
            };

            s_Heard.clear();
            stack.RunFixedUpdate(1.0f);
            stack.RunUpdate(1.0f);
            CHECK(s_Heard == (isInStep ? "suumua" : "suua"));

            s_Heard.clear();
            stack.RunFixedUpdate(1.0f);
            stack.RunUpdate(1.0f);
            CHECK(s_Heard == "nsuumua");
        }
    }
}
