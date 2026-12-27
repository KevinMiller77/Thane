#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "clock_widget.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );

    constexpr float s_Frame = 0.25f;

    class Dashboard : public NativeScript {
    public:
        using NativeScript::AddScreen;

        Clock& Show(const Live<int>& value) {
            Clock& clock = AddScreen("Shown").Add<Clock>();
            clock.Asked = value;

            return clock;
        }
    };

    class Driver : public NativeScript {
    public:
        void Ask(Entity board) {
            board.GetScript<Dashboard>()->Show([] { return ++s_Asked; });
        }

        static inline int s_Asked = 0;
    };

    class AddsOnCreate : public NativeScript {
    protected:
        void OnCreate() override { AddScreen("Fuel"); }
    };

    class TooEarly : public NativeScript {
    public:
        TooEarly() { AddScreen().Add<Clock>().SetName("Early"); }
    };

    class TooLate : public NativeScript {
    protected:
        void OnDestroy() override { AddScreen().Add<Clock>(); }
    };

    class Pause : public AppState {
    public:
        Pause() { PausesBelow = true; }
    };

    using Names = std::vector<std::string>;

    struct Game {
        explicit Game(const std::function<void(Scene&)>& build = [](Scene&) {}) {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, build }, { Str::House, [](Scene&) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame() { RunAppFrame(s_Frame, s_Frame, 5, [](float) {}); }

        static Scene& GetScene() { return *Scenes::GetCurrent(); }

        template<typename Script>
        static Entity Add() {
            Entity entity = GetScene().CreateEntity();
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();

            return entity;
        }

        static Names GetNames() {
            Names names;
            for (const Ref<Screen>& screen : GetScene().GetScreens().GetFromBack())
                names.push_back(screen->GetName());

            return names;
        }
    };
}

TEST_SUITE("Screens of a scene") {
    TEST_CASE("One of the scene is there from its first frame, and goes when the scene is left") {
        int deleted = 0;
        Clock* clock = nullptr;
        Game game([&](Scene& scene) { clock = &scene.AddScreen("Map").Add<Clock>(); });
        CHECK(Game::GetNames() == Names { "Map" });

        Game::RunFrame();
        CHECK(clock->Seconds == s_Frame);
        CHECK(clock->GetBox().Min.Y == 1080.0f);

        clock->Deleted = &deleted;
        Game::GetScene().OnStop();
        CHECK(deleted == 1);

        Scenes::Switch(Str::House);
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
        CHECK(Game::GetNames().empty());
    }

    TEST_CASE("The last picture of a script's screen outlives the script, but not the scene") {
        Game game;
        Entity car = Game::Add<Dashboard>();
        Game::RunFrame();
        car.GetScript<Dashboard>()->AddScreen("Fuel").Closing.Seconds = 1.0f;
        Game::RunFrame();

        Scene& scene = Game::GetScene();
        scene.RemoveEntity(car);
        Game::RunFrame();
        CHECK(Game::GetNames().empty());
        REQUIRE(scene.GetScreens().GetClosing().Get().size() == 1);
        CHECK(scene.GetScreens().GetClosing().Get()[0].Name == "Fuel");

        scene.OnStop();
        CHECK(scene.GetScreens().GetClosing().Get().empty());
    }

    TEST_CASE("One of a script goes at once with the script or its entity, and a new script adds its own") {
        Game game;
        Entity car = Game::Add<AddsOnCreate>();
        Game::RunFrame();
        Entity other = Game::Add<AddsOnCreate>();
        Game::RunFrame();
        CHECK(Game::GetNames() == Names { "Fuel", "Fuel1" });

        car.RemoveComponent<NativeScriptComponent>();
        CHECK(Game::GetNames() == Names { "Fuel1" });

        car.AddComponent<NativeScriptComponent>().Bind<AddsOnCreate>();
        Game::RunFrame();
        CHECK(Game::GetNames() == Names { "Fuel1", "Fuel" });

        Game::GetScene().RemoveEntity(other);
        CHECK(Game::GetNames() == Names { "Fuel" });
    }

    TEST_CASE("When its script goes in a function on the screen, the rest isn't asked, and it is deleted also in a pause") {
        Game game;
        Entity board = Game::Add<Dashboard>();
        Game::RunFrame();
        int asked = 0, deleted = 0;
        Screen& screen = board.GetScript<Dashboard>()->AddScreen();
        Clock& first = screen.Add<Clock>();
        first.Deleted = &deleted;
        first.Asked = [&] {
            Game::GetScene().RemoveEntity(board);
            return 1;
        };
        const Clock& second = screen.Add<Clock>();
        screen.Add<Clock>().Asked = [&] { return ++asked; };

        Game::RunFrame();
        CHECK(second.Seconds == 0.0f);
        CHECK(asked == 0);
        CHECK(Game::GetNames().empty());

        SUBCASE("It goes on") {}
        SUBCASE("In a pause") {
            AppStates::Push(CreateRef<Pause>());
            AppStates::ApplyChanges();
        }
        Game::RunFrame();
        CHECK(deleted == 1);
    }

    TEST_CASE("A function on a screen that is first asked in a pause can stop the whole scene") {
        Game game;
        AppStates::Push(CreateRef<Pause>());
        AppStates::ApplyChanges();
        Game::GetScene().AddScreen().Add<Clock>().Asked = [] {
            Game::GetScene().OnStop();
            return 1;
        };

        Game::RunFrame();
        CHECK(Game::GetNames().empty());
    }

    TEST_CASE("Those of the scene and of its scripts lie in one order") {
        Game game;
        Entity car = Game::Add<Dashboard>();
        Game::RunFrame();

        Game::GetScene().AddScreen("Frame").Layer = 1;
        car.GetScript<Dashboard>()->AddScreen("Fuel");
        Game::GetScene().AddScreen("Map");
        CHECK(Game::GetNames() == Names { "Fuel", "Map", "Frame" });
    }

    TEST_CASE("In slow motion and in a pause it follows the scene, unless it uses the time of the app") {
        Game game;
        const Clock& slow = Game::GetScene().AddScreen().Add<Clock>();
        Screen& goesOn = Game::GetScene().AddScreen();
        goesOn.UsesAppTime = true;
        const Clock& usual = goesOn.Add<Clock>();

        Game::GetScene().ChangeSpeed(0.5f);
        Game::RunFrame();
        CHECK(slow.Seconds == s_Frame * 0.5f);
        CHECK(usual.Seconds == s_Frame);

        AppStates::Push(CreateRef<Pause>());
        AppStates::ApplyChanges();
        Game::RunFrame();
        CHECK(slow.Seconds == s_Frame * 0.5f);
        CHECK(usual.Seconds == s_Frame * 2.0f);
    }

    TEST_CASE("At speed 0 no time passes on it, but its functions are asked") {
        Game game;
        int asked = 0;
        Clock& clock = Game::GetScene().AddScreen().Add<Clock>();
        clock.Asked = [&] { return ++asked; };

        Game::GetScene().ChangeSpeed(0.0f);
        Game::RunFrame();
        Game::RunFrame();
        CHECK(clock.Seconds == 0.0f);
        CHECK(asked == 2);
    }

    TEST_CASE("Asked by another script, the screen is the called one's, and its function belongs to both") {
        Game game;
        Driver::s_Asked = 0;
        Entity driver = Game::Add<Driver>(), board = Game::Add<Dashboard>();
        Game::RunFrame();
        driver.GetScript<Driver>()->Ask(board);
        Game::RunFrame();
        CHECK(Driver::s_Asked == 1);

        SUBCASE("The caller goes first") {
            WarningLog warnings;
            Game::GetScene().RemoveEntity(driver);
            Game::RunFrame();
            CHECK(Game::GetNames() == Names { "Shown" });
            CHECK(warnings.Warnings.size() == 1);
        }
        SUBCASE("The called one goes first") {
            Game::GetScene().RemoveEntity(board);
            Game::RunFrame();
            CHECK(Game::GetNames().empty());
        }
        CHECK(Driver::s_Asked == 1);
    }

    TEST_CASE("A script without a scene, or one that is gone, gets an error and a screen that isn't shown") {
        Game game;
        ErrorLog errors;
        Game::Add<TooEarly>();
        Entity late = Game::Add<TooLate>();
        Game::RunFrame();
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Use OnCreate") != std::string::npos);

        Game::GetScene().RemoveEntity(late);
        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[1].find("Use GetScene()->AddScreen") != std::string::npos);
        CHECK(Game::GetNames().empty());

        Game::Add<TooLate>();
        Game::RunFrame();
        Scenes::Switch(Str::House);
        Game::RunFrame();
        CHECK(errors.Errors.size() == 2);
    }

    TEST_CASE("A scene that a layer runs doesn't show its screens and says so once, but deletes closed ones") {
        WarningLog warnings;
        int deleted = 0;
        Scene map { RenderPassSpecification() };
        map.AddScreen();
        Screen& closed = map.AddScreen();
        closed.Add<Clock>().Deleted = &deleted;
        map.OnPlay();
        closed.Close();
        for (int i = 0; i < 3; i++)
            map.OnUpdateRuntime(s_Frame);
        CHECK(deleted == 1);

        CHECK(std::count_if(warnings.Warnings.begin(), warnings.Warnings.end(), [](const std::string& text) { return text.find("its screens aren't shown") != std::string::npos; }) == 1);
    }
}
