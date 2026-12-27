#include <doctest/doctest.h>

#include <functional>
#include <utility>

#include <Thane.h>

#include "app_frame.h"
#include "clock_widget.h"
#include "error_log.h"

using namespace Thane;

namespace {
    Str( Menu );

    constexpr float s_Frame = 0.25f;

    class Page : public AppState {
    public:
        explicit Page(std::function<void(Page&)> onStart = nullptr) : AppState(Str::Menu), OnStart(std::move(onStart)) {}

        using AppState::AddScreen;

        void OnAttach() override {
            if (OnStart)
                OnStart(*this);
        }

        size_t CountScreens() { return GetScreens().GetFromBack().size(); }

        std::function<void(Page&)> OnStart;
    };

    class TooEarly : public AppState {
    public:
        TooEarly() { AddScreen().Add<Clock>().SetName("Early"); }
    };

    struct Game {
        Game() { Actions::Reset(); }

        ~Game() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            Actions::Reset();
        }

        static void RunFrame() { RunAppFrame(s_Frame, s_Frame, 5, [](float) {}); }

        static Ref<Page> Push(const std::function<void(Page&)>& onStart = nullptr) {
            const Ref<Page> page = CreateRef<Page>(onStart);
            AppStates::Push(page);
            AppStates::ApplyChanges();

            return page;
        }
    };
}

TEST_SUITE("Screens of a state") {
    TEST_CASE("What a state adds in OnAttach is asked and laid out in the next frame, and goes with the state") {
        Game game;
        int deleted = 0;
        Clock* clock = nullptr;
        const Ref<Page> page = Game::Push([&](Page& page) {
            clock = &page.AddScreen().Add<Clock>();
            clock->Asked = [] { return 7; };
            clock->Deleted = &deleted;
            clock->Width = clock->Height = 10.0f;
        });

        Game::RunFrame();
        CHECK(clock->Asked.Get() == 7);
        CHECK(clock->Seconds == s_Frame);
        CHECK(clock->GetBox().Max == Vec2f(10.0f, 1080.0f));

        SUBCASE("Popped") { page->Close(); }
        SUBCASE("Swapped for another") { AppStates::Swap(page, CreateRef<Page>()); }
        Game::RunFrame();
        CHECK(deleted == 1);
        CHECK(page->CountScreens() == 0);

        AppStates::Push(page);
        Game::RunFrame();
        CHECK(page->CountScreens() == 1);
    }

    TEST_CASE("Below a pause the screens stand still, and those of the pause and above it go on") {
        Game game;
        const Clock& below = Game::Push()->AddScreen().Add<Clock>();
        const Ref<Page> pause = Game::Push();
        pause->PausesBelow = true;
        const Clock& paused = pause->AddScreen().Add<Clock>();
        const Clock& above = Game::Push()->AddScreen().Add<Clock>();

        Game::RunFrame();
        CHECK(below.Seconds == 0.0f);
        CHECK(paused.Seconds == s_Frame);
        CHECK(above.Seconds == s_Frame);

        pause->Close();
        Game::RunFrame();
        Game::RunFrame();
        CHECK(below.Seconds == s_Frame);
    }

    TEST_CASE("A screen that a function adds to a state below is seen in the same frame") {
        Game game;
        const Ref<Page> below = Game::Push(), above = Game::Push();
        Clock* added = nullptr;
        above->AddScreen().Add<Clock>().Asked = [&] {
            if (!added) {
                added = &below->AddScreen().Add<Clock>();
                added->Asked = [] { return 7; };
                added->Width = added->Height = 10.0f;
            }

            return 1;
        };

        Game::RunFrame();
        REQUIRE(added);
        CHECK(added->Asked.Get() == 7);
        CHECK(added->GetBox().Max == Vec2f(10.0f, 1080.0f));
    }

    TEST_CASE("A state that isn't on gets an error, and a screen that isn't shown") {
        Game game;
        ErrorLog errors;
        const Ref<TooEarly> early = CreateRef<TooEarly>();
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("Use OnAttach") != std::string::npos);
        CHECK(early->GetScreens().GetFromBack().empty());

        const Ref<Page> page = Game::Push();
        page->Close();
        Game::RunFrame();
        page->AddScreen("Late").Add<Clock>();
        CHECK(errors.Errors.size() == 2);
        CHECK(page->CountScreens() == 0);
    }
}
