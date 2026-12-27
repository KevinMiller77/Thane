#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );

    using Values = std::vector<float>;

    Values s_Parts;
    int s_Done = 0;

    void Show(float part) {
        s_Parts.push_back(part);
    }

    AnimateOptions For(float seconds) {
        return { .Seconds = seconds, .OnDone = [] { s_Done++; } };
    }

    class Lamp : public NativeScript {
    public:
        TimeHandle Glow(const AnimateOptions& options) { return Animate(Show, options); }

        std::function<void()> OnEachUpdate;

    protected:
        void OnUpdate(float ts) override {
            if (OnEachUpdate)
                OnEachUpdate();
        }

        void OnDestroy() override { Animate(Show, For(0.0f)); }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { Animate(Show, For(0.0f)); }
    };

    class Menu : public AppState {
    public:
        Menu() : AppState("Menu") {}

        TimeHandle SlideIn(const AnimateOptions& options) { return Animate(Show, options); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} }, { Str::House, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
            s_Done = 0;
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static Values RunFrame(float ts) {
            s_Parts.clear();
            RunAppFrame(ts, 0.25f, 10, [](float dt) {});

            return s_Parts;
        }

        template<typename Script>
        static Entity Add() {
            Entity entity = Scenes::GetCurrent()->CreateEntity("Lamp");
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();
            RunFrame(0.0f);

            return entity;
        }
    };
}

TEST_SUITE("Animate of each owner") {
    TEST_CASE("That of a script follows the scene's time and ends with the script, without OnDone") {
        Game game;
        Entity lamp = Game::Add<Lamp>();
        Scenes::GetCurrent()->ChangeSpeed(0.5f);
        const TimeHandle glow = lamp.GetScript<Lamp>()->Glow(For(1.0f));
        CHECK(Game::RunFrame(1.0f) == Values { 0.5f });

        ErrorLog errors;
        lamp.RemoveComponent<NativeScriptComponent>();
        CHECK(errors.Errors.size() == 1);
        CHECK_FALSE(glow.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
        CHECK(s_Done == 0);
    }

    TEST_CASE("A script that is called starts its own, so OnDone comes when the caller is gone") {
        Game game;
        Entity lamp = Game::Add<Lamp>(), caller = Game::Add<Lamp>();
        ErrorLog errors;
        caller.GetScript<Lamp>()->OnEachUpdate = [&] {
            lamp.GetScript<Lamp>()->Glow(For(1.0f));
            Scenes::GetCurrent()->RemoveEntity(caller);
        };
        WarningLog warnings;
        Game::RunFrame(0.0f);
        CHECK_FALSE(caller.IsValid());
        CHECK(Game::RunFrame(1.0f) == Values { 1.0f });
        CHECK(s_Done == 1);
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("They don't count as timers, so 1000 of them are no warning") {
        Game game;
        Entity lamp = Game::Add<Lamp>();
        WarningLog warnings;
        for (int i = 0; i < 2000; i++)
            lamp.GetScript<Lamp>()->Glow(For(1.0f));

        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("In a constructor it is an error, and nothing comes") {
        Game game;
        ErrorLog errors;
        Game::Add<TooEarly>();
        CHECK(errors.Errors.size() == 1);
        CHECK(Game::RunFrame(1.0f).empty());
    }

    TEST_CASE("That of a scene ends with it, and also when the script that gave the function is gone") {
        Game game;
        Entity lamp = Game::Add<Lamp>();
        TimeHandle fade;

        SUBCASE("The scene") {
            fade = Scenes::GetCurrent()->Animate(Show, For(2.0f));
            CHECK(Game::RunFrame(1.0f) == Values { 0.5f });
            Scenes::Switch(Str::House);
            Game::RunFrame(0.0f);
        }

        SUBCASE("The script") {
            ErrorLog errors;
            lamp.GetScript<Lamp>()->OnEachUpdate = [&] {
                fade = Scenes::GetCurrent()->Animate(Show, { .Seconds = 2.0f, .Delay = 60.0f });
                Scenes::GetCurrent()->RemoveEntity(lamp);
            };
            Game::RunFrame(0.0f);
            Game::RunFrame(0.0f);
        }

        CHECK_FALSE(fade.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
        CHECK(s_Done == 0);
    }

    TEST_CASE("That of a state follows the app's time and ends when it is popped. Before it is on, it is an error") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        ErrorLog errors;
        CHECK_FALSE(menu->SlideIn(For(2.0f)).IsRunning());
        CHECK(errors.Errors.size() == 1);

        AppStates::Push(menu);
        Game::RunFrame(0.0f);
        Scenes::GetCurrent()->ChangeSpeed(0.0f);
        const TimeHandle slide = menu->SlideIn(For(2.0f));
        CHECK(Game::RunFrame(1.0f) == Values { 0.5f });

        AppStates::Pop(menu);
        Game::RunFrame(0.0f);
        CHECK_FALSE(slide.IsRunning());
        CHECK(Game::RunFrame(5.0f).empty());
        CHECK(s_Done == 0);
    }
}
