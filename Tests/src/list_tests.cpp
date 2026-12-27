#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

#include "clicked_page.h"
#include "warning_log.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    struct ListPage : ClickedPage {
        explicit ListPage(size_t count = 1000) : Total(count) {
            Look item;
            item.Padding = Vec2f();
            Window.Style = CreateRef<UIStyle>();
            Window.Style.Get()->SetLook("ListItem", item);

            Saves.Width = 200.0f;
            Saves.Height = 100.0f;
            Saves.ShowsBar = false;
            Saves.Count = [this] { return Total; };
            Saves.ShowItem = [this](Row& row, size_t index) {
                Shown.push_back(index);
                row.Add<Block>(Vec2f(50.0f, index == Higher ? 40.0f : 20.0f)).SetName("Save" + std::to_string(index));
            };
            Saves.OnChoose = [this](size_t index) { Chosen.push_back(index); };
        }

        std::vector<size_t> TakeShown() {
            std::vector<size_t> shown = std::exchange(Shown, {});
            std::sort(shown.begin(), shown.end());
            return shown;
        }

        void ScrollBy(float down) {
            Saves.ScrollBy({ 0.0f, down });
            RunFrame();
        }

        float GetTop(size_t index) { return 500.0f - Window.Get<Block>("Save" + std::to_string(index)).GetBox().Max.Y; }

        List& Saves = Window.Add<List>();
        size_t Total = 0;
        size_t Higher = 5000;
        std::vector<size_t> Shown, Chosen;
    };
}

TEST_SUITE("List") {
    TEST_CASE("Of 1000 items only those that are seen are made, all in the first frame, and each once") {
        ListPage page;
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1, 2, 3, 4, 5 });
        CHECK(page.GetTop(4) == 80.0f);
        page.RunFrame();
        CHECK(page.Shown.empty());

        page.ScrollBy(40.0f);
        CHECK(page.TakeShown() == std::vector<size_t> { 6, 7 });
        CHECK(page.GetTop(2) == 0.0f);

        page.ScrollBy(1.0e9f);
        CHECK(page.TakeShown() == std::vector<size_t> { 994, 995, 996, 997, 998, 999 });
        CHECK(page.GetTop(999) == 80.0f);
    }

    TEST_CASE("A click tells which one") {
        ListPage page;
        page.RunFrame();
        page.ScrollBy(990.0f);
        page.Click(Vec2f(150.0f, 495.0f));
        page.Click(Vec2f(20.0f, 405.0f));
        CHECK(page.Chosen == std::vector<size_t> { 49, 54 });
    }

    TEST_CASE("Refresh shows all again, and only the game says when") {
        ListPage page;
        page.RunFrame();
        page.TakeShown();
        page.Saves.Refresh();
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1, 2, 3, 4, 5 });
        CHECK(page.GetTop(1) == 20.0f);
    }

    TEST_CASE("When the last one is deleted, Refresh doesn't ask for it any more, also on a screen that stands still") {
        ListPage page(3);
        page.RunFrame();
        page.TakeShown();
        page.Total = 2;
        page.Saves.Refresh();
        SUBCASE("Running") { page.RunFrame(); }
        SUBCASE("Standing still") {
            page.Window.UpdateNew();
            page.Window.LayOut({ 1000.0f, 500.0f });
        }
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1 });
        page.Click(Vec2f(20.0f, 455.0f));
        CHECK(page.Chosen.empty());
    }

    TEST_CASE("Of two presses in one frame, where the first deletes the last one, the second chooses nothing") {
        ListPage page(3);
        page.Saves.OnChoose = [&](size_t index) {
            page.Chosen.push_back(index);
            page.Total--;
        };
        page.RunFrame();
        page.PointAt(Vec2f(20.0f, 450.0f));
        for (int i = 0; i < 2; i++) {
            page.Press();
            page.Release();
        }
        CHECK(page.Chosen == std::vector<size_t> { 2 });
    }

    TEST_CASE("After Refresh a row has nothing of what the game had set on the old one") {
        ListPage page;
        size_t locked = 1;
        std::vector<bool> hovers;
        std::map<size_t, Row*> rows;
        page.Saves.ShowItem = [&](Row& row, size_t index) {
            rows[index] = &row;
            row.Add<Block>(Vec2f(50.0f, 20.0f));
            if (index != locked)
                return;

            row.IsEnabled = false;
            row.Style = "Locked";
            row.OnHover = [&](bool isHovered) { hovers.push_back(isHovered); };
        };
        page.RunFrame();
        page.Click(Vec2f(20.0f, 470.0f));
        CHECK(page.Chosen.empty());
        CHECK(hovers == std::vector<bool> { true });

        locked = 5000;
        page.Saves.Refresh();
        page.RunFrame();
        CHECK(rows.at(1)->Style.empty());
        page.Click(Vec2f(20.0f, 470.0f));
        CHECK(page.Chosen == std::vector<size_t> { 1 });
        page.PointAt(Vec2f(500.0f, 470.0f));
        CHECK(hovers.size() == 1);
    }

    TEST_CASE("Refresh in the middle of a press leaves it on the same item") {
        ListPage page;
        page.RunFrame();
        page.PointAt(Vec2f(20.0f, 470.0f));
        page.Press();
        page.Saves.Refresh();
        page.RunFrame();
        page.PointAt(Vec2f(20.0f, 470.0f));
        page.Release();
        CHECK(page.Chosen == std::vector<size_t> { 1 });
    }

    TEST_CASE("There can be more, fewer or none of them") {
        ListPage page(3);
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1, 2 });
        page.Total = 1000;
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 3, 4, 5 });
        page.ScrollBy(5000.0f);
        page.TakeShown();

        page.Total = 2;
        page.RunFrame();
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1 });
        CHECK(page.GetTop(1) == 20.0f);
        page.Total = 0;
        page.RunFrame();
        page.Click(Vec2f(20.0f, 495.0f));
        CHECK(page.Chosen.empty());
    }

    TEST_CASE("All are as high as the highest that was seen, and the one at the top stays there") {
        ListPage page;
        page.Higher = 27;
        page.Saves.Gap = 5.0f;
        page.RunFrame();
        CHECK(page.GetTop(1) == 25.0f);
        page.ScrollBy(500.0f);
        page.TakeShown();
        page.ScrollBy(25.0f);
        CHECK(page.GetTop(21) == 0.0f);
        page.ScrollBy(100.0f);
        CHECK(page.GetTop(25) == doctest::Approx(10.0f));
        CHECK(page.GetTop(26) == doctest::Approx(55.0f));
        CHECK(page.GetTop(27) == doctest::Approx(90.0f));
    }

    TEST_CASE("Without a width of its own it stays as wide as the widest that was seen, until Refresh") {
        ListPage page;
        WarningLog warnings;
        page.Saves.Width = Thane::Size::Content();
        page.Saves.ShowItem = [&](Row& row, size_t index) {
            row.Add<Block>(Vec2f(index == 3 ? 120.0f : 50.0f, 10.0f));
            row.Add<Space>();
            row.Add<Block>(Vec2f(0.0f, 20.0f)).SetName("End" + std::to_string(index));
        };
        page.RunFrame();
        CHECK(warnings.Warnings.empty());
        CHECK(page.Window.Get<Block>("End1").GetBox().Min.X == 120.0f);
        CHECK(page.Saves.GetBox().GetSize().X == 120.0f);
        page.ScrollBy(400.0f);
        page.RunFrame();
        CHECK(page.Saves.GetBox().GetSize().X == 120.0f);
        page.Saves.Refresh();
        page.RunFrame();
        CHECK(page.Saves.GetBox().GetSize().X == 50.0f);
    }

    TEST_CASE("In a Scroll it makes only what is seen there, and the one at the top stays when a higher one comes") {
        ListPage page;
        page.Saves.IsShown = false;
        Scroll& area = page.Window.Add<Scroll>();
        area.Width = 200.0f;
        area.Height = 100.0f;
        area.ShowsBar = false;
        Column& column = area.Add<Column>();
        column.Add<Block>(Vec2f(50.0f, 30.0f));
        List& list = column.Add<List>();
        list.Count = 1000;
        list.ShowItem = page.Saves.ShowItem;
        page.Higher = 305;
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1, 2, 3, 4 });
        page.RunFrame();
        CHECK(page.Shown.empty());

        area.ScrollBy({ 0.0f, 6030.0f });
        page.RunFrame();
        CHECK(page.TakeShown().size() <= 8);
        CHECK(page.GetTop(300) == 10.0f);
        CHECK(page.GetTop(301) == 50.0f);
        CHECK(list.GetBox().GetSize().Y == 40000.0f);

        area.ScrollBy({ 0.0f, -1.0e9f });
        page.RunFrame();
        CHECK(page.TakeShown().size() <= 5);
        CHECK(page.GetTop(0) == 40.0f);
    }

    TEST_CASE("In a Scroll it keeps the height of the highest one, also where its width isn't exactly the one it was measured with") {
        ListPage page;
        page.Saves.IsShown = false;
        Scroll& area = page.Window.Add<Scroll>();
        area.Offset = { 809.99994f, 0.0f };
        area.Height = 100.0f;
        List& list = area.Add<List>();
        list.Width = 300.0f;
        list.Count = 1000;
        list.ShowItem = page.Saves.ShowItem;
        page.Higher = 2;
        page.RunFrame();
        REQUIRE(list.GetBox().GetSize().X != 300.0f);
        CHECK(list.GetBox().GetSize().Y == 40000.0f);

        area.ScrollBy({ 0.0f, 5000.0f });
        page.RunFrame();
        page.RunFrame();
        CHECK(list.GetBox().GetSize().Y == 40000.0f);
    }

    TEST_CASE("In a Scroll in a Scroll it makes only what is seen in both") {
        ListPage page;
        page.Saves.IsShown = false;
        Scroll& outer = page.Window.Add<Scroll>();
        outer.Height = 100.0f;
        Column& column = outer.Add<Column>();
        column.Add<Block>(Vec2f(50.0f, 30.0f));
        Scroll& inner = column.Add<Scroll>();
        inner.Height = 300.0f;
        List& list = inner.Add<List>();
        list.Count = 1000;
        list.ShowItem = page.Saves.ShowItem;
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 0, 1, 2, 3, 4 });

        outer.ScrollBy({ 0.0f, 1.0e9f });
        inner.ScrollBy({ 0.0f, 2000.0f });
        page.RunFrame();
        CHECK(page.TakeShown() == std::vector<size_t> { 109, 110, 111, 112, 113, 114, 115 });
        CHECK(page.GetTop(110) == 0.0f);
    }

    TEST_CASE("Far down in a very long one all rows are as far from each other as at the top") {
        ListPage page(100000);
        page.Saves.ShowItem = [](Row& row, size_t index) { row.Add<Block>(Vec2f(50.0f, 45.7f)).SetName("Save" + std::to_string(index)); };
        page.RunFrame();
        page.ScrollBy(1.0e9f);
        for (size_t index = 99997; index < 99999; index++)
            CHECK(page.GetTop(index + 1) - page.GetTop(index) == doctest::Approx(45.7f).epsilon(0.0001));
    }

    TEST_CASE("Without a height of its own it is as high as its items, and never higher than the room") {
        ListPage page(4);
        page.Saves.Height = Thane::Size::Content();
        page.RunFrame();
        CheckBox(page.Saves, 0.0f, 420.0f, 200.0f, 80.0f);
        page.Total = 1000;
        page.RunFrame();
        page.RunFrame();
        CheckBox(page.Saves, 0.0f, 0.0f, 200.0f, 500.0f);
        CHECK(page.TakeShown().size() == 26);
    }

    TEST_CASE("While it is shown, the game can close the screen, clear the list or show it again") {
        ListPage page;
        SUBCASE("Close") {
            page.Saves.ShowItem = [&](Row& row, size_t index) {
                row.Add<Block>(Vec2f(50.0f, 20.0f));
                if (index == 2)
                    page.Window.Close();
            };
            page.RunFrame();
            CHECK_FALSE(page.Window.IsOpen());
        }
        SUBCASE("Clear") {
            page.Saves.ShowItem = [&](Row& row, size_t index) {
                row.Add<Block>(Vec2f(50.0f, 20.0f));
                if (index == 2)
                    page.Saves.Clear();
            };
            for (int i = 0; i < 3; i++)
                page.RunFrame();
            CHECK(page.Window.IsOpen());
        }
        SUBCASE("Refresh") {
            page.Saves.ShowItem = [&](Row& row, size_t index) {
                row.Add<Block>(Vec2f(50.0f, 20.0f));
                page.Saves.Refresh();
            };
            for (int i = 0; i < 3; i++)
                page.RunFrame();
            CHECK(page.Window.IsOpen());
        }
    }
}
