#include <doctest/doctest.h>

#include <functional>
#include <limits>
#include <string>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town );

    constexpr float s_Frame = 0.25f;

    struct Meter : Widget {
        int Coins = 0;
    };

    struct OpenTown {
        OpenTown() {
            AppSteps::Reset();
            Actions::Reset();
            Scenes::Use({ { Str::Town, [](Scene&) {} } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            RunFrame(0.0f);
        }

        ~OpenTown() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            AppSteps::Reset();
            Actions::Reset();
        }

        static void RunFrame(float seconds = s_Frame) { RunAppFrame(seconds, s_Frame, 20, [](float) {}); }
    };

    struct Game : OpenTown {
        Scene& World = *Scenes::GetCurrent();
        Screen& Shown = World.AddScreen("Hud");
        Meter& Coins = Shown.Add<Meter>();
    };
}

TEST_SUITE("AnimateValue of a widget") {
    TEST_CASE("A field goes to its value in the time of the scene, and tells when it is there") {
        Game game;
        int ends = 0;
        const TimeHandle moving = game.World.AnimateValue(game.Coins, &Widget::Offset, { 0.0f, 100.0f }, { .Seconds = 1.0f, .OnDone = [&] { ends++; } });
        CHECK(moving.IsRunning());
        Game::RunFrame();
        CHECK(game.Coins.Offset == Vec2f(0.0f, 25.0f));

        SUBCASE("To its end") {
            Game::RunFrame(5.0f);
            CHECK(game.Coins.Offset == Vec2f(0.0f, 100.0f));
            CHECK(ends == 1);
        }
        SUBCASE("With half the speed") {
            game.World.ChangeSpeed(0.5f);
            Game::RunFrame();
            CHECK(game.Coins.Offset == Vec2f(0.0f, 37.5f));
            CHECK(ends == 0);
        }
        SUBCASE("Stopped") {
            TimeHandle(moving).Stop();
            Game::RunFrame(5.0f);
            CHECK(game.Coins.Offset == Vec2f(0.0f, 25.0f));
            CHECK(ends == 0);
        }
    }

    TEST_CASE("The first value is there at once, and one that waits leaves the field alone") {
        Game game;
        game.World.AnimateValue(game.Coins, &Widget::Opacity, 1.0f, { .Seconds = 1.0f, .From = 0.0f });
        game.World.AnimateValue(game.Coins, &Meter::Coins, 9, { .Seconds = 1.0f, .Delay = 1.0f, .From = 5 });
        CHECK(game.Coins.Opacity == 0.0f);
        CHECK(game.Coins.Coins == 0);

        Game::RunFrame(1.0f);
        CHECK(game.Coins.Opacity == 1.0f);
        CHECK(game.Coins.Coins == 5);
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Coins == 7);
    }

    TEST_CASE("A second animation of the same field goes on from where it is, and other fields aren't touched") {
        Game game;
        int ends = 0;
        game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .OnDone = [&] { ends++; } });
        game.World.AnimateValue(game.Coins, &Widget::MinWidth, 100.0f, { .Seconds = 1.0f });
        Game::RunFrame(0.5f);

        game.World.AnimateValue(game.Coins, &Meter::Opacity, 1.0f, { .Seconds = 1.0f });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == 0.75f);
        CHECK(game.Coins.MinWidth == 100.0f);
        CHECK(ends == 0);
    }

    TEST_CASE("When the widget or its screen goes, the animation ends quietly") {
        Game game;
        ErrorLog errors;
        WarningLog warnings;
        int ends = 0;
        float delay = 0.0f;
        for (float each : { 0.0f, 0.5f }) {
            delay = each;
            Meter& other = game.Shown.Add<Meter>();
            const TimeHandle moving = game.World.AnimateValue(other, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .Delay = delay, .OnDone = [&] { ends++; } });
            Game::RunFrame();
            other.Remove();
            Game::RunFrame();
            Game::RunFrame(5.0f);
            CHECK_FALSE(moving.IsRunning());
        }

        const TimeHandle last = game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .OnDone = [&] { ends++; } });
        game.Shown.Close();
        CHECK_FALSE(last.IsRunning());
        Game::RunFrame(5.0f);
        CHECK(ends == 0);
        CHECK(errors.Errors.empty());
        CHECK(warnings.Warnings.empty());
    }

    TEST_CASE("One that isn't on a screen can't be animated") {
        Game game;
        ErrorLog log;
        SUBCASE("Removed") { game.Coins.Remove(); }
        SUBCASE("Its screen is closed") { game.Shown.Close(); }

        CHECK_FALSE(game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f }).IsRunning());
        CHECK(game.Coins.Opacity == 1.0f);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Meter, which isn't on a screen") != std::string::npos);
    }

    TEST_CASE("A time that can't be is said, and nothing is started") {
        Game game;
        ErrorLog log;
        CHECK_FALSE(game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = std::numeric_limits<float>::infinity() }).IsRunning());
        CHECK(log.Errors.size() == 1);
        CHECK(game.Coins.Opacity == 1.0f);
    }
}
