#include <doctest/doctest.h>

#include <Thane.h>

#include "played_menu.h"

using namespace Thane;

namespace {
    class QuarterSecond : public SceneTransition {
    public:
        QuarterSecond() { OutSeconds = InSeconds = 0.25f; }

        void Draw(float covered, const Vec2f& screenSize) override {}
    };

    struct TwoButtons : PlayedMenu {
        TwoButtons() {
            Menu.OnBack = [this] { Page->Close(); };
            High.OnClick = [this] { HighClicks++; };
            Low.OnClick = [this] { LowClicks++; };
            RunFrame(2);
        }

        Ref<MenuPage> Page = Push();
        Screen& Menu = Page->AddScreen();
        Button& High = MenuPage::AddButton(Menu, "High", 100.0f);
        Button& Low = MenuPage::AddButton(Menu, "Low", 0.0f);
        int HighClicks = 0, LowClicks = 0;
    };
}

TEST_SUITE("Keys in menus") {
    TEST_CASE("A menu is used with the keyboard alone") {
        TwoButtons game;
        CHECK_FALSE(game.HasHighlight(game.Menu, "High"));
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(game.Menu, "High"));
        game.PressKey(KeyCode::Enter);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(game.Menu, "Low"));

        game.HoldKey(KeyCode::Enter);
        CHECK(game.IsPressedByKey(game.Menu, game.Low));
        game.LetGoOfKey(KeyCode::Enter);
        CHECK_FALSE(game.IsPressedByKey(game.Menu, game.Low));
        CHECK(game.HighClicks == 1);
        CHECK(game.LowClicks == 1);

        game.PressKey(KeyCode::Tab);
        CHECK(game.HasHighlight(game.Menu, "Low"));
        game.PressKey(KeyCode::Escape);
        CHECK(AppStates::GetFromBottom().empty());
    }

    TEST_CASE("With a gamepad in use, a menu shows the highlight as soon as it opens") {
        PlayedMenu game;
        game.PressGamepad(GamepadCode::North);
        const Ref<MenuPage> page = game.Push();
        Screen& screen = page->AddScreen();
        screen.OnBack = [&] { page->Close(); };
        MenuPage::AddButton(screen, "High", 100.0f);
        MenuPage::AddButton(screen, "Low", 0.0f);
        game.RunFrame(2);
        CHECK(game.HasHighlight(screen, "High"));

        SUBCASE("Stick") { game.MoveGamepad(GamepadCode::LeftStick, { 0.0f, -1.0f }); }
        SUBCASE("Shoulder button") { game.PressGamepad(GamepadCode::RightShoulder); }
        CHECK(game.HasHighlight(screen, "Low"));
        game.PressGamepad(GamepadCode::East);
        CHECK(AppStates::GetFromBottom().empty());
    }

    TEST_CASE("While a key is held a slider goes on after a while, and OnRelease comes when it is let go") {
        PlayedMenu game;
        const Ref<MenuPage> page = game.Push();
        Slider& volume = page->AddScreen().Add<Slider>();
        int changes = 0, releases = 0;
        volume.OnChange = [&](float) { changes++; };
        volume.OnRelease = [&] { releases++; };
        game.RunFrame(2);

        game.PressKey(KeyCode::Right);
        game.HoldKey(KeyCode::Right);
        CHECK(changes == 1);
        game.RunFrame(60);
        CHECK(changes > 4);
        CHECK(releases == 0);
        game.LetGoOfKey(KeyCode::Right);
        CHECK(releases == 1);
    }

    TEST_CASE("What is held when a menu opens counts only after it was let go") {
        PlayedMenu game;
        game.HoldKey(KeyCode::Enter);
        game.MoveGamepad(GamepadCode::LeftStick, { 0.0f, -1.0f });
        const Ref<MenuPage> page = game.Push();
        Screen& screen = page->AddScreen();
        int clicks = 0;
        MenuPage::AddButton(screen, "High", 100.0f).OnClick = [&] { clicks++; };
        MenuPage::AddButton(screen, "Low", 0.0f);
        game.RunFrame(60);
        CHECK(clicks == 0);
        CHECK(game.HasHighlight(screen, "High"));

        game.LetGoOfKey(KeyCode::Enter);
        game.PressKey(KeyCode::Enter);
        CHECK(clicks == 1);
        game.MoveGamepad(GamepadCode::LeftStick, { 0.0f, 0.0f });
        game.MoveGamepad(GamepadCode::LeftStick, { 0.0f, -1.0f });
        CHECK(game.HasHighlight(screen, "Low"));
    }

    TEST_CASE("What is held when another screen of the same menu gets the keys counts there only after it was let go") {
        TwoButtons game;
        game.PressKey(KeyCode::Down);
        game.HoldKey(KeyCode::Down);
        Screen& question = game.Page->AddScreen("Question");
        MenuPage::AddButton(question, "Yes", 100.0f);
        MenuPage::AddButton(question, "No", 0.0f);
        game.RunFrame(60);
        CHECK(game.HasHighlight(question, "Yes"));
        game.LetGoOfKey(KeyCode::Down);
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(question, "No"));

        game.HoldKey(KeyCode::Up);
        question.Close();
        game.RunFrame(60);
        CHECK(game.HasHighlight(game.Menu, "Low"));
    }

    TEST_CASE("Mouse and keys in turn, as the window tells them") {
        TwoButtons game;
        game.PressKey(KeyCode::Down);
        CHECK(game.HasHighlight(game.Menu, "High"));

        game.Send(MouseMovedEvent({ 20.0f, 530.0f }));
        CHECK(game.HasHighlight(game.Menu, "Low"));
        CHECK_FALSE(game.HasHighlight(game.Menu, "High"));
        game.PressKey(KeyCode::Up);
        CHECK(game.HasHighlight(game.Menu, "High"));

        game.RunFrame(3);
        game.Send(MouseMovedEvent({ 20.0f, 530.0f }));
        CHECK(game.HasHighlight(game.Menu, "High"));
        game.Send(MouseButtonPressedEvent(MouseCode::ButtonLeft));
        CHECK(game.HasHighlight(game.Menu, "Low"));
        game.Send(MouseButtonReleasedEvent(MouseCode::ButtonLeft));
        CHECK(game.LowClicks == 1);
    }

    TEST_CASE("While a transition blocks actions, keys press nothing") {
        TwoButtons game;
        const Ref<QuarterSecond> transition = CreateRef<QuarterSecond>();
        transition->BlocksActions = true;
        Scenes::SetTransition(transition);
        game.PressKey(KeyCode::Down);
        Scenes::Switch("Town");
        game.RunFrame(2);
        CHECK(Scenes::IsTransitionBlocking());
        game.PressKey(KeyCode::Enter);
        CHECK(game.HighClicks == 0);

        game.RunFrame(60);
        CHECK_FALSE(Scenes::IsTransitionBlocking());
        game.PressKey(KeyCode::Enter);
        CHECK(game.HighClicks == 1);
    }
}
