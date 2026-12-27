#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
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

        bool IsFocusInView() {
            const AABB2D box = Menu.GetFocus().Get()->GetBox(), view = Saves.GetBox();
            return box.Min.Y >= view.Min.Y && box.Max.Y <= view.Max.Y;
        }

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

        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 2);
        CHECK(game.Saves.GetScrolled().Y == 40.0f);

        game.TurnOff(3, 999);
        game.RunFrame();
        game.PressKey(KeyCode::Down);
        CHECK(game.IsBackFocused());
    }

    TEST_CASE("One press gets past all items that are off, there and back") {
        SavesMenu game;
        game.TurnOff(5, 30);
        SUBCASE("All as high") {}
        SUBCASE("A higher one is made on the way") { game.Higher = 14; }
        game.PressKey(KeyCode::Down, 5);
        CHECK(game.Focused.back() == 4);

        KeyCode there = KeyCode::Down;
        SUBCASE("Arrows") {}
        SUBCASE("Tab") { there = KeyCode::Tab; }
        game.PressKey(there);
        CHECK(game.Focused.back() == 31);
        CHECK(game.IsFocusInView());
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 4);
        CHECK(game.IsFocusInView());
        CHECK(game.Focused.size() == 7);
    }

    TEST_CASE("A held arrow goes on past those that are off too, and out of the list after the last one") {
        SavesMenu game;
        game.Total = 62;
        game.TurnOff(3, 59);
        game.PressKey(KeyCode::Down);
        game.HoldKey(KeyCode::Down);
        game.RunFrame(120);
        CHECK(game.Focused == std::vector<size_t> { 0, 1, 2, 60, 61 });
        CHECK(game.IsBackFocused());
    }

    TEST_CASE("At the last one that isn't off, a held arrow asks for the others once, and again when it is pressed again") {
        SavesMenu game;
        game.TurnOff(2, 999);
        game.Back.IsEnabled = false;
        game.PressKey(KeyCode::Down);
        int asked = 0;
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            asked += index == 999;
        };
        game.HoldKey(KeyCode::Down);
        game.RunFrame(120);
        CHECK(game.Focused == std::vector<size_t> { 0, 1 });
        CHECK(asked == 1);
        game.LetGoOfKey(KeyCode::Down);
        game.PressKey(KeyCode::Down);
        CHECK(asked == 2);
    }

    TEST_CASE("Arrows get past an item that can't be seen, there and back") {
        SavesMenu game;
        const auto showItem = game.Saves.ShowItem;
        bool isHidden = false;
        SUBCASE("A gap") {}
        SUBCASE("Hidden, but to be reached when it is off") { isHidden = true; }
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            if (index != 4)
                return;

            row.Opacity = isHidden ? 1.0f : 0.0f;
            row.IsShown = !isHidden;
            row.CanFocusWhenOff = isHidden;
        };
        game.Saves.Refresh();
        game.RunFrame();
        game.PressKey(KeyCode::Down, 5);
        CHECK(game.Focused == std::vector<size_t> { 0, 1, 2, 3, 5 });
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused.back() == 3);
    }

    TEST_CASE("What is in an item that is off may look for others while it goes") {
        struct Badge : Widget {
            ~Badge() override {
                if (IsAsking)
                    CHECK(Menu->Get<Button>("Back").GetName() == "Back");
            }

            Screen* Menu = nullptr;
            bool IsAsking = false;
        };
        SavesMenu game;
        game.TurnOff(5, 30);
        game.PressKey(KeyCode::Down, 5);
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            Badge& badge = row.Add<Badge>();
            badge.Menu = &game.Menu;
            badge.IsAsking = index == 20;
        };
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 31);
    }

    TEST_CASE("The game may remove what is below the list while a key asks for the next item") {
        SavesMenu game;
        game.TurnOff(5, 999);
        game.PressKey(KeyCode::Down, 5);
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            if (index == 50)
                game.Back.Remove();
        };
        game.HoldKey(KeyCode::Down);
        CHECK(game.Focused.back() == 4);
    }

    TEST_CASE("In a list as high as all its items in a scroll, the next one is reached too, and not what is below the list") {
        SavesMenu game;
        game.TurnOff(5, 30);
        Scroll& page = game.Menu.Add<Scroll>();
        page.Width = 200.0f;
        page.Height = 100.0f;
        Column& inside = page.Add<Column>();
        Button& above = inside.Add<Button>("Above");
        List& levels = inside.Add<List>();
        levels.Width = 200.0f;
        levels.Count = 40;
        levels.ShowItem = game.Saves.ShowItem;
        std::vector<size_t> focused;
        levels.OnFocus = [&](size_t index) { focused.push_back(index); };
        inside.Add<Button>("Under");
        game.All.IsShown = false;
        game.RunFrame(3);

        game.PressKey(KeyCode::Down, 6);
        CHECK(focused == std::vector<size_t> { 0, 1, 2, 3, 4 });
        game.PressKey(KeyCode::Down);
        CHECK(focused.back() == 31);
        game.PressKey(KeyCode::Up);
        CHECK(focused.back() == 4);
        game.PressKey(KeyCode::Up, 5);
        CHECK(game.Menu.GetFocus().Get() == &above);
    }

    TEST_CASE("One that is off is reached if it says so") {
        SavesMenu game;
        game.TurnOff(1, 999);
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            row.CanFocusWhenOff = index == 40;
        };
        game.Saves.Refresh();
        game.RunFrame();
        game.PressKey(KeyCode::Down, 2);
        CHECK(game.Focused == std::vector<size_t> { 0, 40 });
    }

    TEST_CASE("When all were off, a key finds the one that was turned on meanwhile") {
        SavesMenu game;
        game.TurnOff(0, 999);
        game.Back.IsEnabled = false;
        game.RunFrame(2);
        CHECK_FALSE(game.Menu.GetFocus().Get());
        game.Off.erase(700);
        SUBCASE("With a way back") {}
        SUBCASE("Without one") { game.Menu.OnBack = nullptr; }
        game.RunFrame(2);
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused == std::vector<size_t> { 700 });
    }

    TEST_CASE("When the one with the focus is turned off and with it all in view, the nearest gets it") {
        SavesMenu game;
        game.Back.IsEnabled = false;
        game.TurnOff(3, 499);
        game.TurnOff(501, 509);
        game.PressKey(KeyCode::Down, 4);
        CHECK(game.Focused.back() == 500);
        game.TurnOff(500, 500);
        game.RunFrame(3);
        CHECK(game.Focused.back() == 510);
        CHECK(game.IsFocusInView());
    }

    TEST_CASE("SetNext to a list is an error, and the nearest that way is taken") {
        SavesMenu game;
        game.TurnOff(0, 998);
        game.Back.SetNext(Side::Top, game.Saves.GetName());
        ErrorLog log;
        game.RunFrame(2);
        game.PressKey(KeyCode::Down, 2);
        REQUIRE(game.IsBackFocused());
        game.Saves.ScrollBy({ 0.0f, -30000.0f });
        game.RunFrame(2);
        game.PressKey(KeyCode::Up);
        CHECK(game.Focused == std::vector<size_t> { 999, 999 });
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("The game may close the screen while a key asks for the next item") {
        SavesMenu game;
        game.TurnOff(5, 999);
        const auto showItem = game.Saves.ShowItem;
        game.Saves.ShowItem = [&, showItem](Row& row, size_t index) {
            showItem(row, index);
            if (index == 50)
                game.Menu.Close();
        };
        const Ref<Screen> menu = game.Page->GetScreens().GetFromBack().front();
        game.PressKey(KeyCode::Down, 5);
        SUBCASE("Down") { game.PressKey(KeyCode::Down); }
        SUBCASE("Tab") { game.PressKey(KeyCode::Tab); }
        SUBCASE("The focus was lost") {
            game.TurnOff(0, 4);
            game.Back.IsEnabled = false;
            game.PressKey(KeyCode::Down);
        }
        CHECK_FALSE(menu->IsOpen());
    }

    TEST_CASE("Keys get back into a list in which everything in view is off, to the last one that isn't") {
        SavesMenu game;
        game.TurnOff(5, 999);
        game.PressKey(KeyCode::Down, 5);
        CHECK(game.Focused.back() == 4);
        game.PressKey(KeyCode::Down);
        REQUIRE(game.IsBackFocused());
        game.Saves.ScrollBy({ 0.0f, 9000.0f });
        game.RunFrame(2);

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

        game.All.IsShown = false;
        Column& column = game.Menu.Add<Column>();
        column.GoesAround = true;
        Button& above = column.Add<Button>("Above");
        List& levels = column.Add<List>();
        levels.Width = levels.Height = 100.0f;
        levels.Count = 1000;
        levels.ShowItem = game.Saves.ShowItem;
        game.RunFrame(3);
        REQUIRE(game.Menu.GetFocus().Get() == &above);
        game.PressKey(KeyCode::Up);
        CHECK(levels.GetScrolled().Y == 19900.0f);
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
            CHECK(game.IsFocusInView());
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

    TEST_CASE("Another item that moves under the focus is told, and a Refresh in OnFocus doesn't go on forever") {
        SavesMenu game;
        std::vector<char> letters = { 'a', 'b', 'c', 'd' };
        std::string beside;
        bool isMarking = false;
        SUBCASE("Only shown beside the list") {}
        SUBCASE("With a mark on the one that is shown") { isMarking = true; }

        game.Saves.Count = [&] { return letters.size(); };
        game.Saves.OnFocus = [&](size_t index) {
            beside += letters[index];
            if (isMarking)
                game.Saves.Refresh();
        };
        game.PressKey(KeyCode::Down, 3);
        CHECK(beside.back() == 'c');

        beside.clear();
        letters.erase(letters.begin() + 2);
        game.Saves.Refresh();
        game.RunFrame(5);
        CHECK(beside == "d");
    }

    TEST_CASE("The mouse tells it too, and Refresh leaves the focus where it is but tells it again") {
        SavesMenu game;
        game.Send(MouseMovedEvent({ 20.0f, 25.0f }));
        game.RunFrame();
        CHECK(game.Focused == std::vector<size_t> { 2 });
        game.Saves.Refresh();
        game.RunFrame(2);
        CHECK(game.Focused == std::vector<size_t> { 2, 2 });

        game.PressKey(KeyCode::Down);
        game.Saves.Refresh();
        game.RunFrame(2);
        CHECK(game.Focused == std::vector<size_t> { 2, 2, 3, 3 });
        game.PressKey(KeyCode::Down);
        CHECK(game.Focused.back() == 4);
    }
}
