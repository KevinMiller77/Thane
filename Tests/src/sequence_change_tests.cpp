#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town );

    struct Lamp {
        float Light = 0.0f;
        int Moths = 0;
    };

    struct Night {
        Night() { Street.AddComponent<Lamp>(); }

        std::function<void()> Note(char letter) {
            return [this, letter] { Heard += letter; };
        }

        Lamp& GetLamp() { return Street.GetComponent<Lamp>(); }
        void RunFrame(float seconds) { Calls.Update(seconds, seconds); }

        std::string Heard;
        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
        Entity Street = World->CreateEntity("Street");
        TimedCalls Calls;
    };

    class Menu : public AppState {
    public:
        Sequence Start() { return StartSequence(); }
    };

    struct Game {
        Game() {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene& scene) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame(float ts) { RunAppFrame(ts, 0.25f, 20, [](float dt) {}); }
    };
}

TEST_SUITE("Changes in a sequence") {
    TEST_CASE("The next step comes when a change is done, in a long frame too, and the next change goes on from there") {
        Night night;
        night.Calls.StartSequence()
            .Change(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f, .OnDone = night.Note('a') })
            .Do(night.Note('b'))
            .Change(night.Street, &Lamp::Light, 3.0f, { .Seconds = 1.0f, .Delay = 0.5f })
            .Do(night.Note('c'));
        night.RunFrame(0.5f);
        CHECK(night.GetLamp().Light == 0.5f);
        CHECK(night.Heard.empty());

        night.RunFrame(1.5f);
        CHECK(night.Heard == "ab");
        CHECK(night.GetLamp().Light == 2.0f);
        night.RunFrame(0.5f);
        CHECK(night.Heard == "abc");
        CHECK(night.GetLamp().Light == 3.0f);
    }

    TEST_CASE("A step whose entity is gone is passed over with a warning") {
        Night night;
        Sequence intro = night.Calls.StartSequence().Wait(1.0f).Change(night.Street, &Lamp::Light, 1.0f, { .Seconds = 1.0f }).Do(night.Note('a'));
        WarningLog warnings;
        SUBCASE("The entity") { night.World->RemoveEntity(night.Street); }
        SUBCASE("The component") { night.Street.RemoveComponent<Lamp>(); }
        SUBCASE("The scene") { night.World = nullptr; }

        night.RunFrame(1.0f);
        CHECK(night.Heard == "a");
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(warnings.Warnings[0].find("the Lamp of Street") != std::string::npos);
        CHECK_FALSE(intro.IsRunning());
    }

    TEST_CASE("What a step can't have is an error, and the sequence goes on") {
        Game game;
        Ref<Menu> menu = CreateRef<Menu>();
        AppStates::Push(menu);
        Game::RunFrame(0.0f);
        Entity hero = Scenes::GetCurrent()->CreateEntity("Hero");
        hero.AddComponent<MoverComponent2D>();

        ErrorLog errors;
        bool isDone = false;
        SUBCASE("A time of its own") { menu->Start().Animate([](float) {}, { .Seconds = 0.0f, .UsesAppTime = true }).Do([&] { isDone = true; }); }
        SUBCASE("No function") { menu->Start().Animate(nullptr, { .Seconds = 1.0f }).Do([&] { isDone = true; }); }
        SUBCASE("Not a number of times") { menu->Start().Change(hero, &TransformComponent::Scale, 2.0f, { .Seconds = 1.0f, .Times = 0 }).Do([&] { isDone = true; }); }
        SUBCASE("A mover") { menu->Start().Change(hero, &TransformComponent::Translation, 2.0f, { .Seconds = 1.0f }).Do([&] { isDone = true; }); }

        Game::RunFrame(0.0f);
        CHECK(errors.Errors.size() == 1);
        CHECK(isDone);
    }
}
