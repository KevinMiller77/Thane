#include <doctest/doctest.h>

#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <Thane.h>
#include <Core/AppSteps.h>

#include "app_frame.h"
#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town );
    Str( Menu );

    constexpr float s_Frame = 0.25f;

    struct Meter : Widget {
        Live<float> Amount = 0.0f;
        std::optional<float> Limit;
        Live<std::optional<Vec4f>> Tint;
        int Coins = 0;

        Fields( Amount, Tint );
    };

    class Hud : public NativeScript {
    public:
        using NativeScript::AddScreen;
        using NativeScript::AnimateValue;
        using NativeScript::StartSequence;
    };

    class Page : public AppState {
    public:
        Page() : AppState(Str::Menu) {}

        using AppState::AddScreen;
        using AppState::AnimateValue;
        using AppState::StartSequence;
    };

    struct Going {};

    class TellsItGoes : public NativeScript {
    protected:
        void OnDestroy() override { Events::Send(Going()); }
    };

    class Pause : public AppState {
    public:
        Pause() { PausesBelow = true; }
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
        static void Push(const Ref<AppState>& state) {
            AppStates::Push(state);
            AppStates::ApplyChanges();
        }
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

    TEST_CASE("A Live gets a fixed value, so a function in it is gone") {
        Game game;
        int asked = 0;
        game.Coins.Amount = [&] { asked++; return 4.0f; };
        Game::RunFrame();
        const int askedBefore = asked;

        game.World.AnimateValue(game.Coins, &Meter::Amount, 8.0f, { .Seconds = 1.0f });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Amount.Get() == 6.0f);
        CHECK(asked == askedBefore + 1);
    }

    TEST_CASE("A function that wasn't asked yet says where it begins") {
        Game game;
        Meter& added = game.Shown.Add<Meter>();
        added.Amount = [] { return 4.0f; };
        added.Tint = [] { return std::optional(Vec4f(1.0f)); };
        game.World.AnimateValue(added, &Meter::Amount, 8.0f, { .Seconds = 1.0f });
        game.World.AnimateValue(added, &Meter::Tint, Vec4f(0.0f), { .Seconds = 1.0f });
        CHECK(added.Amount.Get() == 4.0f);
        Game::RunFrame(0.5f);
        CHECK(added.Amount.Get() == 6.0f);
        CHECK(added.Tint.Get() == Vec4f(0.5f));
    }

    TEST_CASE("The function in a Live is asked once for each start, also if it may give nothing") {
        Game game;
        Meter& added = game.Shown.Add<Meter>();
        int asked = 0;
        added.Tint = [&] { asked++; return std::optional(Vec4f(1.0f)); };
        SUBCASE("By the scene") { game.World.AnimateValue(added, &Meter::Tint, Vec4f(0.0f), { .Seconds = 1.0f }); }
        SUBCASE("In a sequence") { game.World.StartSequence().AnimateValue(added, &Meter::Tint, Vec4f(0.0f), { .Seconds = 1.0f }); }

        Game::RunFrame(0.0f);
        CHECK(asked == 1);
        CHECK(added.Tint.Get() == Vec4f(1.0f));
    }

    TEST_CASE("A function that animates its own field while it is asked doesn't ask itself again") {
        Game game;
        int asked = 0;
        game.Coins.Amount = [&] {
            if (++asked < 100)
                game.World.AnimateValue(game.Coins, &Meter::Amount, 8.0f, { .Seconds = 1.0f });
            return 4.0f;
        };
        SUBCASE("In its frame") {}
        SUBCASE("At a start") { game.World.AnimateValue(game.Coins, &Meter::Amount, 8.0f, { .Seconds = 1.0f }); }

        Game::RunFrame(0.0f);
        CHECK(asked == 1);
        Game::RunFrame(1.0f);
        Game::RunFrame(1.0f);
        CHECK(game.Coins.Amount.Get() == 8.0f);
    }

    TEST_CASE("A function that closes the screen while it is asked starts nothing") {
        Game game;
        const ErrorLog log;
        game.Coins.Tint = [&]() -> std::optional<Vec4f> {
            game.Shown.Close();
            return std::nullopt;
        };
        CHECK_FALSE(game.World.AnimateValue(game.Coins, &Meter::Tint, Vec4f(0.0f), { .Seconds = 1.0f }).IsRunning());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("isn't on a screen") != std::string::npos);
    }

    TEST_CASE("A field without a value needs one to begin with") {
        Game game;
        ErrorLog log;
        SUBCASE("It is given one") {
            game.World.AnimateValue(game.Coins, &Meter::Limit, 10.0f, { .Seconds = 1.0f, .From = 0.0f });
            game.World.AnimateValue(game.Coins, &Meter::Tint, Vec4f(1.0f), { .Seconds = 1.0f, .From = Vec4f(0.0f) });
            Game::RunFrame(0.5f);
            CHECK(game.Coins.Limit == 5.0f);
            CHECK(game.Coins.Tint.Get() == Vec4f(0.5f));
            CHECK(log.Errors.empty());
        }
        SUBCASE("It has one already") {
            game.Coins.Limit = 20.0f;
            game.World.AnimateValue(game.Coins, &Meter::Limit, 10.0f, { .Seconds = 1.0f });
            Game::RunFrame(0.5f);
            CHECK(game.Coins.Limit == 15.0f);
        }
        SUBCASE("There is none") {
            CHECK_FALSE(game.World.AnimateValue(game.Coins, &Meter::Limit, 10.0f, { .Seconds = 1.0f }).IsRunning());
            CHECK_FALSE(game.Coins.Limit.has_value());
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Meter on Hud that has no value yet") != std::string::npos);
        }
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

    TEST_CASE("Its function may close the screen or remove the widget") {
        Game game;
        int ends = 0, asked = 0;
        bool closesScreen = false;
        SUBCASE("The screen") { closesScreen = true; }
        SUBCASE("The widget") {}

        game.Shown.IsShown = [&] { asked++; return true; };
        Game::RunFrame();
        const int askedBefore = asked;
        game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 0.1f, .OnDone = [&] {
            ends++;
            closesScreen ? game.Shown.Close() : game.Coins.Remove();
        } });
        const TimeHandle other = game.World.AnimateValue(game.Coins, &Widget::MinWidth, 100.0f, { .Seconds = 1.0f });
        Game::RunFrame();
        CHECK(ends == 1);
        CHECK_FALSE((other.IsRunning() && closesScreen));
        CHECK(game.World.GetScreens().GetFromBack().size() == (closesScreen ? 0 : 1));
        if (closesScreen)
            CHECK(asked == askedBefore);

        Game::RunFrame();
        CHECK_FALSE(other.IsRunning());
        CHECK(ends == 1);
    }

    TEST_CASE("Finish goes to the last value and tells it, also while it waits, and with the widget gone it does nothing") {
        Game game;
        int ends = 0;
        float delay = 0.0f;
        bool isGone = false;
        SUBCASE("On its way") {}
        SUBCASE("It waits") { delay = 1.0f; }
        SUBCASE("The widget is gone") { isGone = true; }

        TimeHandle moving = game.World.AnimateValue(game.Coins, &Widget::MinWidth, 100.0f, { .Seconds = 1.0f, .Delay = delay, .OnDone = [&] { ends++; } });
        Game::RunFrame();
        if (isGone)
            game.Coins.Remove();
        moving.Finish();
        CHECK_FALSE(moving.IsRunning());
        CHECK(ends == (isGone ? 0 : 1));
        if (!isGone)
            CHECK(game.Coins.MinWidth == 100.0f);
    }

    TEST_CASE("In a pause it stands still, unless it or its screen has the time of the app") {
        Game game;
        bool goesOn = false;
        SUBCASE("The scene is paused") { game.World.SetPaused(true); }
        SUBCASE("A state pauses it") { Game::Push(CreateRef<Pause>()); }
        SUBCASE("The screen has the time of the app") {
            game.Shown.UsesAppTime = true;
            game.World.SetPaused(true);
            goesOn = true;
        }

        game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
        game.World.AnimateValue(game.Coins, &Widget::MinWidth, 100.0f, { .Seconds = 1.0f, .UsesAppTime = true });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == (goesOn ? 0.5f : 1.0f));
        CHECK(game.Coins.MinWidth == 50.0f);
    }

    TEST_CASE("One of a script ends with the script, also on a screen of the scene") {
        Game game;
        Entity owner = game.World.CreateEntity();
        owner.AddComponent<NativeScriptComponent>().Bind<Hud>();
        Game::RunFrame();

        const TimeHandle moving = owner.GetScript<Hud>()->AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == 0.5f);

        game.World.RemoveEntity(owner);
        Game::RunFrame(0.25f);
        Game::RunFrame(0.25f);
        CHECK_FALSE(moving.IsRunning());
        CHECK(game.Coins.Opacity == 0.5f);
    }

    TEST_CASE("One of a script has the time of the screen, and not the speed of the scene or of its entity") {
        Game game;
        Entity owner = game.World.CreateEntity();
        owner.AddComponent<NativeScriptComponent>().Bind<Hud>();
        owner.AddComponent<SpeedComponent>().Speed = 0.5f;
        Game::RunFrame();

        float speed = 1.0f, wanted = 0.5f;
        bool usesAppTime = false;
        SUBCASE("On a screen of the scene") {}
        SUBCASE("The same in slow motion") {
            speed = 0.5f;
            wanted = 0.75f;
        }
        SUBCASE("On one with the time of the app in slow motion") {
            speed = 0.5f;
            usesAppTime = true;
        }
        SUBCASE("On one with the time of the app while the scene stands still") {
            speed = 0.0f;
            usesAppTime = true;
        }

        game.Shown.UsesAppTime = usesAppTime;
        game.World.ChangeSpeed(speed);
        Game::RunFrame(0.0f);
        owner.GetScript<Hud>()->AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == wanted);
    }

    TEST_CASE("It ends with the state or the scene that started it, also on a screen of another one") {
        Game game;
        int ends = 0;
        const Ref<Page> page = CreateRef<Page>();
        Game::Push(page);
        Meter& meter = page->AddScreen().Add<Meter>();
        TimeHandle moving;
        Meter* moved = &meter;
        SUBCASE("The state") {
            moved = &game.Coins;
            moving = page->AnimateValue(*moved, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .OnDone = [&] { ends++; } });
            Game::RunFrame(0.5f);
            AppStates::Pop(page);
            AppStates::ApplyChanges();
        }
        SUBCASE("The scene") {
            moving = game.World.AnimateValue(*moved, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .OnDone = [&] { ends++; } });
            Game::RunFrame(0.5f);
            Scenes::Shutdown();
        }

        CHECK_FALSE(moving.IsRunning());
        AppStates::UpdateScreens(5.0f);
        if (Scene* scene = Scenes::GetCurrent())
            scene->GetScreens().Update(5.0f, 5.0f, false);
        CHECK(moved->Opacity == 0.5f);
        CHECK(ends == 0);
    }

    TEST_CASE("While a scene is left it starts none, as nothing else, and says so") {
        Game game;
        const Ref<Page> page = CreateRef<Page>();
        Game::Push(page);
        Meter& meter = page->AddScreen().Add<Meter>();
        game.World.CreateEntity("Keeper").AddComponent<NativeScriptComponent>().Bind<TellsItGoes>();
        Game::RunFrame();

        TimeHandle started;
        const Listener hears = Events::Listen<Going>([&](const Going&) { started = game.World.AnimateValue(meter, &Widget::Opacity, 0.0f, { .Seconds = 1.0f }); });
        const ErrorLog log;
        Scenes::Shutdown();
        CHECK_FALSE(started.IsRunning());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("AnimateValue is called while the scene") != std::string::npos);

        AppStates::UpdateScreens(5.0f);
        CHECK(meter.Opacity == 1.0f);
    }

    TEST_CASE("1000 at once all come to their end") {
        Game game;
        int ends = 0;
        std::vector<Meter*> meters;
        for (int i = 0; i < 1000; i++) {
            meters.push_back(&game.Shown.Add<Meter>());
            game.World.AnimateValue(*meters.back(), &Widget::Opacity, 0.0f, { .Seconds = 0.5f, .OnDone = [&] { ends++; } });
        }

        Game::RunFrame();
        CHECK(meters[999]->Opacity == 0.5f);
        Game::RunFrame();
        CHECK(meters[999]->Opacity == 0.0f);
        CHECK(ends == 1000);
    }

    TEST_CASE("One of a state goes on while the scene is paused") {
        Game game;
        const Ref<Page> page = CreateRef<Page>();
        Game::Push(page);
        Meter& meter = page->AddScreen().Add<Meter>();
        page->AnimateValue(meter, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
        game.World.SetPaused(true);
        Game::RunFrame(0.5f);
        CHECK(meter.Opacity == 0.5f);
    }

    TEST_CASE("The app has it too") {
        const auto start = [](Application& app, Meter& meter) { return app.AnimateValue(meter, &Meter::Amount, 1.0f, { .Seconds = 1.0f }); };
        CHECK(std::is_same_v<decltype(start(*Application::Get(), std::declval<Meter&>())), TimeHandle>);
    }

    TEST_CASE("As a step of a sequence it goes on from where the last one ended") {
        Game game;
        int ends = 0;
        Sequence intro = game.World.StartSequence();
        intro.AnimateValue(game.Coins, &Widget::Offset, { 100.0f, 0.0f }, { .Seconds = 1.0f }).AnimateValue(game.Coins, &Widget::Offset, { 100.0f, 50.0f }, { .Seconds = 1.0f }).Do([&] { ends++; });

        SUBCASE("To its end") {
            Game::RunFrame(1.5f);
            CHECK(game.Coins.Offset == Vec2f(100.0f, 25.0f));
            Game::RunFrame(0.5f);
            CHECK(game.Coins.Offset == Vec2f(100.0f, 50.0f));
        }
        SUBCASE("Finished") {
            Game::RunFrame(0.5f);
            intro.Finish();
            CHECK(game.Coins.Offset == Vec2f(100.0f, 50.0f));
        }
        SUBCASE("The widget goes on the way") {
            WarningLog log;
            Game::RunFrame(0.5f);
            game.Coins.Remove();
            Game::RunFrame(0.5f);
            Game::RunFrame(0.5f);
            REQUIRE_FALSE(log.Warnings.empty());
            CHECK(log.Warnings[0].find("AnimateValue can't change Meter, because it isn't there") != std::string::npos);
        }

        CHECK(ends == 1);
    }

    TEST_CASE("In a Together two fields go at the same time, and of two steps for one field the second wins") {
        Game game;
        game.World.StartSequence().Together([&](Sequence& steps) {
            steps.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
            steps.AnimateValue(game.Coins, &Widget::MinWidth, 50.0f, { .Seconds = 1.0f });
            steps.AnimateValue(game.Coins, &Widget::MinWidth, 100.0f, { .Seconds = 1.0f });
        });
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == 0.5f);
        CHECK(game.Coins.MinWidth == 50.0f);
        Game::RunFrame(0.5f);
        CHECK(game.Coins.MinWidth == 100.0f);
    }

    TEST_CASE("With Repeat a sequence goes through its steps again") {
        Game game;
        const Sequence blinking = game.World.StartSequence().AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = 1.0f, .From = 1.0f }).Repeat(2);
        Game::RunFrame(1.5f);
        CHECK(game.Coins.Opacity == 0.5f);
        CHECK(blinking.IsRunning());
        Game::RunFrame(0.5f);
        CHECK(game.Coins.Opacity == 0.0f);
        CHECK_FALSE(blinking.IsRunning());
    }

    TEST_CASE("A time that can't be is said, and nothing is started") {
        Game game;
        ErrorLog log;
        CHECK_FALSE(game.World.AnimateValue(game.Coins, &Widget::Opacity, 0.0f, { .Seconds = std::numeric_limits<float>::infinity() }).IsRunning());
        CHECK(log.Errors.size() == 1);
        CHECK(game.Coins.Opacity == 1.0f);
    }
}
