#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>

#include "played_menu.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    struct LongMenu : PlayedMenu {
        explicit LongMenu(int count = 10) {
            Look none;
            none.Size = none.Padding = Vec2f();
            Menu.Style = CreateRef<UIStyle>();
            Menu.Style.Get()->SetLook("ScrollBar", none);
            Menu.OnBack = [this] { Page->Close(); };
            Area.Width = 200.0f;
            Area.Height = 120.0f;
            for (int i = 0; i < count; i++)
                AddButton(Inside, "Button" + std::to_string(i));
            Back.SetName("Back");
            Back.Width = 200.0f;
            Back.Height = 50.0f;
        }

        static Button& AddButton(Widget& parent, const std::string& name) {
            Button& button = parent.Add<Button>();
            button.SetName(name);
            button.Width = 200.0f;
            button.Height = 50.0f;

            return button;
        }

        std::string PressAndFind(KeyCode key) {
            PressKey(key);
            return GetFocused();
        }

        std::string GetFocused() {
            const Widget* focused = Menu.GetFocus().Get();
            return focused ? focused->GetName() : "";
        }

        float GetScrolled() const { return Inside.GetBox().Max.Y - Area.GetBox().Max.Y; }

        Ref<MenuPage> Page = Push();
        Screen& Menu = Page->AddScreen();
        Column& All = Menu.Add<Column>();
        Scroll& Area = All.Add<Scroll>();
        Column& Inside = Area.Add<Column>();
        Button& Back = All.Add<Button>();
    };

    struct LongTextMenu : LongMenu {
        LongTextMenu() : LongMenu(0) {
            Inside.Add<Block>(Vec2f(200.0f, 360.0f));
            Area.WheelStep = 60.0f;
            RunFrame();
        }

        Button& Read = AddButton(Inside, "Read");
    };
}

TEST_SUITE("Scrolling by keys") {
    TEST_CASE("It scrolls as far as needed for the next one, and is left after the last one") {
        LongMenu game(4);
        game.RunFrame();
        CHECK(game.PressAndFind(KeyCode::Down) == "Button0");
        CHECK(game.PressAndFind(KeyCode::Down) == "Button1");
        CHECK(game.GetScrolled() == 0.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Button2");
        CHECK(game.GetScrolled() == 30.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Button3");
        CHECK(game.GetScrolled() == 80.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Back");
        CHECK(game.PressAndFind(KeyCode::Up) == "Button3");
        CHECK(game.PressAndFind(KeyCode::Up) == "Button2");
        CHECK(game.GetScrolled() == 80.0f);
        CHECK(game.PressAndFind(KeyCode::Up) == "Button1");
        CHECK(game.GetScrolled() == 50.0f);
    }

    TEST_CASE("A page that goes around shows its end first, and is left only sideways") {
        LongMenu game(4);
        game.Inside.GoesAround = true;
        game.Inside.Add<Block>(Vec2f(200.0f, 60.0f));
        game.RunFrame();
        for (int i = 0; i < 4; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.PressAndFind(KeyCode::Down) == "Button3");
        CHECK(game.GetScrolled() == 140.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Button0");
        CHECK(game.GetScrolled() == 0.0f);
        CHECK(game.PressAndFind(KeyCode::Up) == "Button3");
    }

    TEST_CASE("Words before the first and after the last one can be read too") {
        LongMenu game(0);
        for (const char* name : { "Above", "Below" }) {
            Panel& words = game.Inside.Add<Panel>();
            words.Height = 100.0f;
            if (name == std::string("Above"))
                game.AddButton(game.Inside, "Middle");
        }
        game.Area.WheelStep = 60.0f;
        game.RunFrame();
        CHECK(game.PressAndFind(KeyCode::Down) == "Middle");
        CHECK(game.GetScrolled() == 30.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Middle");
        CHECK(game.GetScrolled() == 90.0f);
        game.PressKey(KeyCode::Down);
        CHECK(game.PressAndFind(KeyCode::Down) == "Back");

        game.PressKey(KeyCode::Up);
        for (int i = 0; i < 3; i++)
            game.PressKey(KeyCode::Up);
        CHECK(game.GetFocused() == "Middle");
        CHECK(game.GetScrolled() == 0.0f);
    }

    TEST_CASE("From outside only what is seen in it is reached") {
        LongMenu game;
        Row& row = game.Menu.Add<Row>();
        row.Place = Place::TopRight;
        Button& beside = game.AddButton(row, "Beside");
        beside.Offset = { 0.0f, -270.0f };
        game.RunFrame();
        for (int i = 0; i < 6; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.GetFocused() == "Button5");
        CHECK(game.PressAndFind(KeyCode::Right) == "Beside");
        CHECK(game.PressAndFind(KeyCode::Left) == "Back");
        CHECK(game.GetScrolled() == 180.0f);
    }

    TEST_CASE("With a gamepad a menu opens where its focus is, in its first frame") {
        LongMenu game;
        const Button& start = game.Menu.Get<Button>("Button7");
        game.Menu.Get<Button>("Button7").StartsFocused = true;
        game.MoveGamepad(GamepadCode::North, { 1.0f, 0.0f });
        CHECK(game.Menu.GetFocus().IsHighlighted(start));
        CHECK(game.GetScrolled() == 280.0f);
        CHECK(start.GetBox().Min.Y == game.Area.GetBox().Min.Y);
    }

    TEST_CASE("The right stick scrolls and leaves the focus, and the next key brings it back before it does more") {
        LongMenu game;
        int clicks = 0;
        game.Menu.Get<Button>("Button0").OnClick = [&] { clicks++; };
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        game.MoveGamepad(GamepadCode::RightStick, { 0.0f, -1.0f });
        const float before = game.GetScrolled();
        game.RunFrame(15);
        CHECK(game.GetScrolled() - before == doctest::Approx(300.0f).epsilon(0.01));
        game.MoveGamepad(GamepadCode::RightStick, { 0.0f, 0.0f });
        CHECK(game.GetFocused() == "Button0");

        SUBCASE("Accept") {
            game.PressKey(KeyCode::Enter);
            CHECK(clicks == 0);
            CHECK(game.GetScrolled() == 0.0f);
            game.PressKey(KeyCode::Enter);
            CHECK(clicks == 1);
        }
        SUBCASE("Down") {
            CHECK(game.PressAndFind(KeyCode::Down) == "Button0");
            CHECK(game.GetScrolled() == 0.0f);
            CHECK(game.PressAndFind(KeyCode::Down) == "Button1");
        }
    }

    TEST_CASE("The right stick also scrolls a text in which nothing can have the focus") {
        LongMenu game(0);
        Panel& words = game.Inside.Add<Panel>();
        words.Height = 500.0f;
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        CHECK(game.GetFocused() == "Back");
        game.MoveGamepad(GamepadCode::RightStick, { 0.0f, -1.0f });
        game.RunFrame(60);
        CHECK(game.GetScrolled() == 380.0f);
        CHECK(game.GetFocused() == "Back");
    }

    TEST_CASE("The right stick at the end of where the focus is leaves the others alone") {
        LongMenu game(4);
        Scroll& beside = game.Menu.Add<Scroll>();
        beside.Place = Place::TopRight;
        beside.Width = beside.Height = 100.0f;
        beside.Add<Block>(Vec2f(100.0f, 500.0f));
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        game.MoveGamepad(GamepadCode::RightStick, { 0.0f, -1.0f });
        game.RunFrame(60);
        CHECK(game.GetScrolled() == 80.0f);
        CHECK(beside.GetScrolled().Y == 0.0f);
    }

    TEST_CASE("Keys get past a text that is longer than the view, there and back") {
        LongTextMenu game;
        CHECK(game.PressAndFind(KeyCode::Down) == "Read");
        for (float scrolled : { 60.0f, 120.0f, 180.0f, 240.0f, 290.0f }) {
            CHECK(game.PressAndFind(KeyCode::Down) == "Read");
            CHECK(game.GetScrolled() == scrolled);
        }
        CHECK(game.PressAndFind(KeyCode::Down) == "Back");
        CHECK(game.PressAndFind(KeyCode::Up) == "Read");
        CHECK(game.GetScrolled() == 0.0f);
    }

    TEST_CASE("In the middle of a long text a key back scrolls back, one that presses only shows the focus, and so does each after the wheel") {
        LongTextMenu game;
        int clicks = 0;
        game.Read.OnClick = [&] { clicks++; };
        for (int i = 0; i < 5; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.GetScrolled() == 240.0f);

        SUBCASE("Back") {
            game.PressKey(KeyCode::Up);
            CHECK(game.GetScrolled() == 180.0f);
        }
        SUBCASE("Accept") {
            game.PressKey(KeyCode::Enter);
            CHECK(game.GetScrolled() == 0.0f);
            CHECK(clicks == 0);
        }
        SUBCASE("The wheel") {
            game.Area.ScrollBy({ 0.0f, 10.0f });
            game.PressKey(KeyCode::Down);
            CHECK(game.GetScrolled() == 0.0f);
        }
        CHECK(game.GetFocused() == "Read");
    }

    TEST_CASE("Below a list in the scroll the text is read on, also when the items of the list get higher meanwhile") {
        LongMenu game(0);
        List& levels = game.Inside.Add<List>();
        float height = 20.0f;
        levels.Count = 3;
        levels.ShowItem = [&](Row& row, size_t) { row.Height = height; };
        game.Inside.Add<Block>(Vec2f(200.0f, 600.0f));
        game.Area.WheelStep = 60.0f;
        game.RunFrame(2);
        for (int i = 0; i < 6; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.GetScrolled() == 180.0f);

        height = 30.0f;
        levels.Refresh();
        game.RunFrame(2);
        const float before = game.GetScrolled();
        game.PressKey(KeyCode::Down);
        CHECK(game.GetScrolled() == before + 60.0f);
    }

    TEST_CASE("Up in a text below a list scrolls back step by step, and only then goes on in the list") {
        LongMenu game(0);
        List& levels = game.Inside.Add<List>();
        levels.Count = 3;
        levels.ShowItem = [](Row& row, size_t) { row.Height = 20.0f; };
        std::vector<size_t> focused;
        levels.OnFocus = [&](size_t index) { focused.push_back(index); };
        game.Inside.Add<Block>(Vec2f(200.0f, 600.0f));
        game.Area.WheelStep = 60.0f;
        game.RunFrame(2);
        for (int i = 0; i < 6; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.GetScrolled() == 180.0f);

        for (float scrolled : { 120.0f, 60.0f, 0.0f }) {
            game.PressKey(KeyCode::Up);
            CHECK(game.GetScrolled() == scrolled);
        }
        CHECK(focused == std::vector<size_t> { 0, 1, 2 });
        game.PressKey(KeyCode::Up);
        CHECK(focused.back() == 1);
    }

    TEST_CASE("Once keys have reached a button, one that is pushed out of view is shown first again") {
        LongMenu game(0);
        Block& above = game.Inside.Add<Block>(Vec2f(200.0f, 0.0f));
        game.AddButton(game.Inside, "First");
        game.AddButton(game.Inside, "Second");
        game.Inside.Add<Block>(Vec2f(200.0f, 600.0f));
        game.Area.WheelStep = 60.0f;
        game.RunFrame();
        for (int i = 0; i < 5; i++)
            game.PressKey(KeyCode::Down);
        CHECK(game.GetFocused() == "Second");
        CHECK(game.GetScrolled() == 180.0f);
        for (int i = 0; i < 4; i++)
            game.PressKey(KeyCode::Up);
        REQUIRE(game.GetFocused() == "First");
        CHECK(game.GetScrolled() == 0.0f);

        above.Content.Y = 500.0f;
        game.RunFrame(2);
        CHECK(game.PressAndFind(KeyCode::Down) == "First");
        CHECK(game.GetScrolled() == 430.0f);
        CHECK(game.PressAndFind(KeyCode::Down) == "Second");
    }

    TEST_CASE("In a scroll inside another one, what is cut off there isn't reached") {
        LongMenu game(0);
        game.Area.Height = 300.0f;
        game.Inside.Gap = 60.0f;
        game.AddButton(game.Inside, "Above");
        Scroll& inner = game.Inside.Add<Scroll>();
        inner.Height = 100.0f;
        Column& items = inner.Add<Column>();
        for (int i = 0; i < 6; i++)
            game.AddButton(items, "Item" + std::to_string(i));
        game.RunFrame();
        inner.ScrollBy({ 0.0f, 100.0f });
        game.RunFrame();
        CHECK(game.PressAndFind(KeyCode::Down) == "Above");
        CHECK(game.PressAndFind(KeyCode::Down) == "Item2");
    }
}
