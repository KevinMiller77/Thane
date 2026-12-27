#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>

#include "app_frame.h"

#ifdef THN_PLATFORM_MACOS
#include "drawn_picture.h"
#endif

using namespace Thane;

namespace {
    Str( Pause );
    Str( Shop  );

    using Names = std::vector<std::string>;

    template<int Kind>
    class Page : public AppState {
    public:
        explicit Page(const std::string& name) : AppState(name) {}

        void OnAttach() override {
            Screen& screen = AddScreen(GetName());
            screen.Closing = { .Seconds = 1.0f, .Opacity = 0.0f };
        }

        void OnDetach() override {
            if (ClosesItself)
                GetScreens().CloseAll();
        }

        bool ClosesItself = false;
    };

    using Menu = Page<0>;
    using Dialog = Page<1>;

    struct Game {
        Game() { Actions::Reset(); }

        ~Game() {
            AppStates::Shutdown();
            Actions::Reset();
        }

        static void RunFrame(float seconds = 0.25f) { RunAppFrame(seconds, 0.25f, 5, [](float) {}); }

        template<typename State>
        static Ref<State> Push(const std::string& name) {
            const Ref<State> state = CreateRef<State>(name);
            AppStates::Push(state);
            RunFrame();
            RunFrame();

            return state;
        }

        static void Pop(const Ref<AppState>& state) {
            AppStates::Pop(state);
            AppStates::ApplyChanges();
        }

        static Names FindPicturesAt(size_t place) {
            Names names;
            for (const ClosingScreens* pictures : AppStates::FindPicturesAt(place)) {
                for (const ClosingScreen& picture : pictures->Get())
                    names.push_back(picture.Name);
            }

            return names;
        }

        static Names ListDrawn() {
            Names names;
            for (const AppStates::DrawnInOrder& one : AppStates::ListDrawnFromBottom())
                names.push_back(one.State ? one.State->GetName() : "Picture of " + one.Pictures->Get()[0].Name);

            return names;
        }
    };
}

TEST_SUITE("Closing of a state") {
    TEST_CASE("The state goes at once, and the last picture of its screens stays until the motion is done") {
        Game game;
        const Ref<Menu> menu = Game::Push<Menu>(Str::Pause);
        SUBCASE("Popped") { menu->ClosesItself = false; }
        SUBCASE("Its screen closed in OnDetach") { menu->ClosesItself = true; }

        Game::Pop(menu);
        CHECK(menu.use_count() == 1);
        CHECK_FALSE(AppStates::Has<Menu>());
        CHECK(Game::FindPicturesAt(0) == Names { Str::Pause });

        Game::RunFrame(0.5f);
        CHECK(Game::FindPicturesAt(0) == Names { Str::Pause });
        Game::RunFrame(0.5f);
        CHECK(Game::FindPicturesAt(0).empty());
    }

    TEST_CASE("Opened again, the old picture goes, but not that of another state with the same name") {
        Game game;
        Game::Pop(Game::Push<Menu>(Str::Pause));
        REQUIRE(Game::FindPicturesAt(0).size() == 1);

        SUBCASE("The same") {
            AppStates::Push(CreateRef<Menu>(Str::Pause));
            AppStates::ApplyChanges();
            CHECK(Game::FindPicturesAt(0).empty());
        }
        SUBCASE("Another") {
            AppStates::Push(CreateRef<Dialog>(Str::Pause));
            AppStates::ApplyChanges();
            CHECK(Game::FindPicturesAt(0) == Names { Str::Pause });
        }
    }

    TEST_CASE("Swapped, the old picture lies below the new state") {
        Game game;
        const Ref<Menu> menu = Game::Push<Menu>(Str::Pause);
        AppStates::Swap(menu, CreateRef<Dialog>(Str::Shop));
        AppStates::ApplyChanges();
        CHECK(Game::FindPicturesAt(0) == Names { Str::Pause });
        CHECK(Game::FindPicturesAt(1).empty());
    }

    TEST_CASE("Swapped for a new one of the same type and name, that has the name and takes the place of the old picture") {
        Game game;
        const Ref<Menu> old = Game::Push<Menu>(Str::Pause);
        const Ref<Menu> built = CreateRef<Menu>(Str::Pause);
        AppStates::Swap(old, built);
        AppStates::ApplyChanges();
        CHECK(built->GetName() == Str::Pause);
        CHECK(Game::FindPicturesAt(0).empty());
        CHECK(Game::FindPicturesAt(1).empty());
    }

    TEST_CASE("Drawn are the states that are seen, each picture between those it was between, and nothing below one that hides it") {
        Game game;
        const Ref<Menu> low = Game::Push<Menu>("Low"), gone = Game::Push<Menu>("Gone"), high = Game::Push<Menu>("High"), top = Game::Push<Menu>("Top");
        Game::Pop(gone);
        CHECK(Game::ListDrawn() == Names { "Low", "Picture of Gone", "High", "Top" });
        Game::Pop(top);
        CHECK(Game::ListDrawn() == Names { "Low", "Picture of Gone", "High", "Picture of Top" });
        Game::Pop(low);
        CHECK(Game::ListDrawn() == Names { "Picture of Low", "Picture of Gone", "High", "Picture of Top" });

        high->HidesBelow = true;
        CHECK(Game::ListDrawn() == Names { "High", "Picture of Top" });
    }

    TEST_CASE("Between other states a picture stays where it was, also when those go") {
        Game game;
        const Ref<Menu> low = Game::Push<Menu>("Low"), middle = Game::Push<Menu>("Middle"), high = Game::Push<Menu>("High");
        SUBCASE("From the top") {
            Game::Pop(high);
            CHECK(Game::FindPicturesAt(2) == Names { "High" });
            Game::Pop(middle);
            CHECK(Game::FindPicturesAt(1) == Names { "Middle", "High" });
            Game::Pop(low);
        }
        SUBCASE("From the bottom") {
            Game::Pop(low);
            Game::Pop(middle);
            CHECK(Game::FindPicturesAt(0) == Names { "Low", "Middle" });
            Game::Pop(high);
        }

        CHECK(Game::FindPicturesAt(0) == Names { "Low", "Middle", "High" });
    }

    TEST_CASE("With no motion nothing stays, and at the end of the app everything goes") {
        Game game;
        const Ref<Menu> menu = Game::Push<Menu>(Str::Pause);
        SUBCASE("No motion") {
            menu->GetScreens().GetFromBack()[0]->Closing = {};
            Game::Pop(menu);
        }
        SUBCASE("The end") {
            Game::Pop(menu);
            AppStates::Shutdown();
        }

        CHECK(Game::FindPicturesAt(0).empty());
    }

    TEST_CASE("A picture that is hidden while it fades is gone, and doesn't show up when what hid it goes") {
        Scenes::Use({ { Str::Shop, [](Scene&) {} } }, Scenes::GetID(Str::Shop));
        Scenes::Start();
        Game game;
        const Ref<Menu> low = Game::Push<Menu>("Low"), menu = Game::Push<Menu>("Main");
        ScreenList& ofScene = Scenes::GetCurrent()->GetScreens();
        ofScene.Add("Hud").Closing.Seconds = 1.0f;
        Game::RunFrame();

        const Ref<Dialog> settings = CreateRef<Dialog>("Settings");
        settings->HidesBelow = settings->PausesBelow = true;
        menu->GetScreens().CloseAll();
        ofScene.CloseAll();
        AppStates::Pop(low);
        AppStates::Push(settings);
        AppStates::ApplyChanges();
        REQUIRE(menu->GetScreens().GetClosing().Get().size() == 1);
        REQUIRE(ofScene.GetClosing().Get().size() == 1);
        REQUIRE(Game::FindPicturesAt(0) == Names { "Low" });

        Game::RunFrame(0.0f);
        SUBCASE("Use") {
            AppStates::Use({ CreateRef<Dialog>("Game") });
            AppStates::ApplyChanges();
            CHECK(Game::FindPicturesAt(0) == Names { "Settings" });
        }
        SUBCASE("Pop") {
            Game::Pop(settings);
            CHECK(menu->GetScreens().GetClosing().Get().empty());
            CHECK(Game::FindPicturesAt(0).empty());
            CHECK(Game::FindPicturesAt(1) == Names { "Settings" });
        }

        CHECK(ofScene.GetClosing().Get().empty());
        Scenes::Shutdown();
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("A state that another one hid leaves no picture, or it would flash up below that one") {
        if (!DrawnPicture::CanDraw())
            return;

        Game game;
        const auto draw = [] {
            DrawnPicture picture(8, 8, [] {
                for (const AppStates::DrawnInOrder& one : AppStates::ListDrawnFromBottom())
                    one.State->GetScreens().DrawFromBack();
            });
        };

        Game::Push<Menu>("Main");
        draw();
        const Ref<Menu> settings = CreateRef<Menu>("Settings");
        settings->HidesBelow = true;
        AppStates::Push(settings);
        Game::RunFrame();
        Game::RunFrame();
        draw();

        AppStates::Use({ CreateRef<Dialog>("Game") });
        AppStates::ApplyChanges();
        CHECK(Game::FindPicturesAt(0) == Names { "Settings" });
    }
#endif
}
