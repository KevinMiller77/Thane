#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

#include "clicked_page.h"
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
}
