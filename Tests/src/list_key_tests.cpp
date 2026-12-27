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
                row.Height = index == Higher ? 40.0f : 20.0f;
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

        size_t Total = 1000, Higher = 5000, Asked = 0;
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

    TEST_CASE("Past items that are off keys go on also when a higher one is made on the way") {
        SavesMenu game;
        game.TurnOff(5, 30);
        game.Higher = 14;
        game.PressKey(KeyCode::Down, 5);
        float scrolled = game.Saves.GetScrolled().Y;
        for (int i = 0; i < 40 && game.Focused.back() == 4; i++) {
            game.PressKey(KeyCode::Down);
            CHECK(game.Saves.GetScrolled().Y > scrolled);
            scrolled = game.Saves.GetScrolled().Y;
        }
        CHECK(game.Focused.back() == 31);
    }

    TEST_CASE("Keys get back into a list in which everything in view is off, to the last one that isn't") {
        SavesMenu game;
        game.TurnOff(5, 999);
        game.PressKey(KeyCode::Down, 5);
        CHECK(game.Focused.back() == 4);
        game.Saves.WheelStep = 50000.0f;
        game.PressKey(KeyCode::Down, 2);
        REQUIRE(game.IsBackFocused());

        SUBCASE("Arrows") { game.PressKey(KeyCode::Up); }
        SUBCASE("Tab backwards") { game.PressGamepad(GamepadCode::LeftShoulder); }
        game.RunFrame();
        CHECK(game.Focused.back() == 4);
        CHECK_FALSE(game.IsBackFocused());
        CHECK(game.Saves.GetScrolled().Y == 80.0f);
    }

    TEST_CASE("A menu opens on the first one that isn't off, also if that isn't in view") {
        SavesMenu game;
        game.TurnOff(0, 499);
        Screen& other = game.Page->AddScreen();
        List& levels = other.Add<List>();
        levels.Width = levels.Height = 100.0f;
        levels.Count = 1000;
        levels.ShowItem = game.Saves.ShowItem;
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(levels.GetScrolled().Y == 9920.0f);
    }

    TEST_CASE("A list in which all are off is passed by, and isn't asked again in each frame") {
        SavesMenu game;
        game.TurnOff(0, 999);
        Button& top = game.Menu.Add<Button>("Top");
        top.Place = Place::TopLeft;
        top.Width = 200.0f;
        top.Height = 50.0f;
        game.All.Offset = { 0.0f, -100.0f };
        game.RunFrame(2);
        for (KeyCode key : { KeyCode::Up, KeyCode::Up, KeyCode::Down })
            game.PressKey(key);
        CHECK(game.IsBackFocused());
        CHECK(game.Asked == 999);
        game.PressKey(KeyCode::Up);
        CHECK(game.Menu.GetFocus().Get() == &top);
        game.PressKey(KeyCode::Down);
        CHECK(game.IsBackFocused());

        top.IsEnabled = game.Back.IsEnabled = false;
        game.RunFrame(2);
        CHECK_FALSE(game.Menu.GetFocus().Get());
        game.Asked = 0;
        game.RunFrame(5);
        CHECK(game.Asked == 0);

        game.Total = 1001;
        game.RunFrame(2);
        game.PressKey(KeyCode::Enter);
        CHECK(game.Chosen == std::vector<size_t> { 1000 });
    }

    TEST_CASE("When the column around the list goes around, a key leads to the first or the last one of the list") {
        SavesMenu game;
        game.All.GoesAround = true;
        Button& top = game.All.Add<Button>("Below");
        top.Width = 200.0f;
        top.Height = 40.0f;
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        game.PressKey(KeyCode::Up);
        REQUIRE(game.Menu.GetFocus().Get() == &top);
        game.Saves.ScrollBy({ 0.0f, 9000.0f });
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused == std::vector<size_t> { 0, 0 });
        CHECK(game.Saves.GetScrolled().Y == 0.0f);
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

    TEST_CASE("When a higher one is made, the one with the focus is still seen, and each key goes one on") {
        SavesMenu game;
        game.Higher = 8;
        for (size_t i = 0; i < 12; i++) {
            game.PressKey(KeyCode::Down);
            CHECK(game.Focused.back() == i);

            const AABB2D box = game.Menu.GetFocus().Get()->GetBox(), view = game.Saves.GetBox();
            CHECK(box.Min.Y >= view.Min.Y);
            CHECK(box.Max.Y <= view.Max.Y);
        }
    }

    TEST_CASE("A key after some were deleted in the same frame asks for none that is gone") {
        SavesMenu game;
        game.Saves.GoesAround = true;
        game.PressKey(KeyCode::Down);
        game.Asked = 0;
        game.Total = 9;
        game.HoldKey(KeyCode::Up);
        CHECK(game.Asked == 8);
        CHECK(game.Focused.back() == 8);
    }

    TEST_CASE("The game may close the screen while Tab asks a list for its last item") {
        SavesMenu game;
        game.Total = 8;
        game.PressKey(KeyCode::Down, 9);
        REQUIRE(game.IsBackFocused());

        game.Total = 1000;
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            if (index == 999)
                game.Menu.Close();
        };
        const Ref<Screen> menu = game.Page->GetScreens().GetFromBack().front();
        game.PressGamepad(GamepadCode::LeftShoulder);
        CHECK_FALSE(menu->IsOpen());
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

    TEST_CASE("When the last ones go, the nearest one has the focus") {
        SavesMenu game;
        game.PressKey(KeyCode::Down, 31);
        game.Total = 12;
        game.RunFrame(2);
        CHECK(game.Focused.back() == 11);
        game.Total = 0;
        game.RunFrame(2);
        CHECK(game.IsBackFocused());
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
