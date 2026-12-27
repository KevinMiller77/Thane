#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <Thane.h>

#include "played_menu.h"

using namespace Thane;

namespace {
    struct SavesMenu : PlayedMenu {
        SavesMenu() {
            Look none, item;
            item.Padding = none.Size = none.Padding = Vec2f();
            Menu.Style = CreateRef<UIStyle>();
            Menu.Style.Get()->SetLook("ScrollBar", none);
            Menu.Style.Get()->SetLook("ListItem", item);
            Menu.OnBack = [this] { Page->Close(); };

            Saves.Width = 200.0f;
            Saves.Height = 100.0f;
            Saves.Count = [this] { return Total; };
            Saves.ShowItem = [this](Row& row, size_t index) {
                Asked = std::max(Asked, index);
                row.Height = 20.0f;
                row.IsEnabled = [this, index] { return !Off.contains(index); };
            };
            Saves.OnFocus = [this](size_t index) { Focused.push_back(index); };
            Saves.OnChoose = [this](size_t index) { Chosen.push_back(index); };
            Back.SetName("Back");
            Back.Width = 200.0f;
            Back.Height = 40.0f;
            RunFrame();
        }

        void PressKey(KeyCode key, int times = 1) {
            for (int i = 0; i < times; i++)
                PlayedMenu::PressKey(key);
            RunFrame();
        }

        void TurnOff(size_t first, size_t last) {
            for (size_t i = first; i <= last; i++)
                Off.insert(i);
        }

        bool IsBackFocused() { return Menu.GetFocus().Get() == &Back; }

        size_t Total = 1000, Asked = 0;
        std::set<size_t> Off;
        std::vector<size_t> Focused, Chosen;
        Ref<MenuPage> Page = Push();
        Screen& Menu = Page->AddScreen();
        Column& All = Menu.Add<Column>();
        List& Saves = All.Add<List>();
        Button& Back = All.Add<Button>();
    };
}

TEST_SUITE("List by keys") {
    TEST_CASE("Each key goes to the next one, also to those that weren't there yet, and tells it") {
        SavesMenu game;
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused == std::vector<size_t> { 0 });
        game.PressKey(KeyCode::Down, 30);
        CHECK(game.Focused.size() == 31);
        CHECK(game.Focused.back() == 30);
        CHECK(game.Saves.GetScrolled() == Vec2f(0.0f, 520.0f));
        game.PressKey(KeyCode::Enter);
        CHECK(game.Chosen == std::vector<size_t> { 30 });
        game.PressKey(KeyCode::Up, 10);
        CHECK(game.Focused.back() == 20);
        game.PressKey(KeyCode::Tab, 2);
        CHECK(game.Focused.back() == 22);
    }

    TEST_CASE("After the last one comes what is below the list, and the way back leads to the last one") {
        SavesMenu game;
        game.Total = 8;
        game.PressKey(KeyCode::Down, 9);
        CHECK(game.IsBackFocused());
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 7);
    }

    TEST_CASE("With GoesAround both ends lead to the other one") {
        SavesMenu game;
        game.Saves.GoesAround = true;
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 999);
        CHECK(game.Saves.GetScrolled().Y == 19900.0f);
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 0);
        CHECK(game.Saves.GetScrolled().Y == 0.0f);
    }

    TEST_CASE("With GoesAround it goes to the first one that isn't off, however many are off at the ends") {
        SavesMenu game;
        game.Saves.GoesAround = true;
        game.TurnOff(0, 1);
        game.TurnOff(900, 999);
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused == std::vector<size_t> { 2 });
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 899);

        game.Saves.WheelStep = 1000.0f;
        game.PressKey(KeyCode::Down, 2);
        CHECK(game.Focused.back() == 899);
        CHECK(game.Saves.GetScrolled().Y == 19900.0f);
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 2);

        game.TurnOff(3, 999);
        game.RunFrame();
        game.Saves.WheelStep = 50000.0f;
        game.PressKey(KeyCode::Down, 2);
        CHECK(game.IsBackFocused());
    }

    TEST_CASE("Keys get past more items that are off than fit into the view, there and back") {
        SavesMenu game;
        game.TurnOff(5, 30);
        game.PressKey(KeyCode::Down, 5);
        CHECK(game.Focused.back() == 4);
        SUBCASE("Arrows") {
            game.PressKey(KeyCode::Down, 12);
            CHECK(game.Focused[5] == 31);
            game.PressKey(KeyCode::Up, 20);
            CHECK(std::find(game.Focused.begin() + 6, game.Focused.end(), 4) != game.Focused.end());
        }
        SUBCASE("Tab") {
            game.PressKey(KeyCode::Tab);
            CHECK(game.Focused.back() == 31);
        }
    }

    TEST_CASE("Tab goes through all of them, on to what is beside, and from there to the first one") {
        SavesMenu game;
        game.All.GoesAround = true;
        game.TurnOff(0, 0);
        game.TurnOff(998, 999);
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 1);
        game.Saves.GoesAround = true;
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 997);
        game.PressKey(KeyCode::Tab);
        CHECK(game.IsBackFocused());
        game.PressKey(KeyCode::Tab);
        CHECK(game.Focused.back() == 1);
    }

    TEST_CASE("A key after some were deleted in the same frame asks for none that is gone") {
        SavesMenu game;
        game.Saves.GoesAround = true;
        game.PressKey(KeyCode::Down);
        game.Asked = 0;
        game.Total = 9;
        game.Menu.GetFocus().Move(Side::Top);
        CHECK(game.Asked == 8);
        game.RunFrame();
        CHECK(game.Focused.back() == 8);
    }

    TEST_CASE("Scrolled far away, the one with the focus is kept, and keys go on from there") {
        SavesMenu game;
        game.PressKey(KeyCode::Down, 4);
        CHECK(game.Focused.back() == 3);
        SUBCASE("With the right stick") {
            game.MoveGamepad(GamepadCode::RightStick, { 0.0f, -1.0f });
            game.RunFrame(120);
            game.MoveGamepad(GamepadCode::RightStick, { 0.0f, 0.0f });
        }
        SUBCASE("At once") {
            game.Saves.ScrollBy({ 0.0f, 9000.0f });
            game.RunFrame();
        }
        CHECK(game.Saves.GetScrolled().Y > 1000.0f);
        CHECK(game.Focused.back() == 3);

        game.PressKey(KeyCode::Down);
        CHECK(game.Saves.GetScrolled().Y == 60.0f);
        CHECK(game.Focused.back() == 3);
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 4);
    }

    TEST_CASE("The mouse tells it too, and Refresh leaves the focus where it is") {
        SavesMenu game;
        game.Send(MouseMovedEvent({ 20.0f, 25.0f }));
        game.RunFrame();
        CHECK(game.Focused == std::vector<size_t> { 2 });
        game.Saves.Refresh();
        game.RunFrame(2);
        CHECK(game.Focused == std::vector<size_t> { 2 });

        game.PressKey(KeyCode::Down);
        game.Saves.Refresh();
        game.RunFrame(2);
        CHECK(game.Focused == std::vector<size_t> { 2, 3 });
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 4);
    }
}
