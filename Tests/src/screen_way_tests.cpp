#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "focused_page.h"

using namespace Thane;

namespace {
    struct WayPage : FocusedPage {
        Button& Add(const std::string& name, float left, float bottom, float width = 100.0f, Widget* parent = nullptr) {
            Button& button = AddButton(name, left, bottom, parent);
            button.Width = width;
            return button;
        }

        std::string Go(Side side) {
            Window.GetFocus().Move(side);
            return GetFocused();
        }

        void StartAt(Widget& widget) {
            RunFrame();
            Window.GetFocus().Remember(widget);
        }
    };

    struct FourInGrid : WayPage {
        FourInGrid() { RunFrame(); }

        Button& TopLeft = Add("TopLeft", 0.0f, 100.0f);
        Button& TopRight = Add("TopRight", 200.0f, 100.0f);
        Button& LowLeft = Add("LowLeft", 0.0f, 0.0f);
        Button& LowRight = Add("LowRight", 200.0f, 0.0f);
    };
}

TEST_SUITE("The next one that way") {
    TEST_CASE("In a grid it goes one place, and stays at the ends") {
        FourInGrid page;
        CHECK(page.Go(Side::Right) == "TopRight");
        CHECK(page.Go(Side::Right) == "TopRight");
        CHECK(page.Go(Side::Bottom) == "LowRight");
        CHECK(page.Go(Side::Bottom) == "LowRight");
        CHECK(page.Go(Side::Left) == "LowLeft");
        CHECK(page.Go(Side::Left) == "LowLeft");
        CHECK(page.Go(Side::Top) == "TopLeft");
        CHECK(page.Go(Side::Top) == "TopLeft");
    }

    TEST_CASE("The first key after the mouse only shows the highlight") {
        FourInGrid page;
        ScreenFocus::UseMouse();
        CHECK(page.Go(Side::Right) == "TopLeft");
        CHECK(page.IsHighlighted(page.TopLeft));
        CHECK(page.Go(Side::Right) == "TopRight");

        page.MoveMouse(page.LowRight);
        CHECK(page.Go(Side::Left) == "LowLeft");
    }

    TEST_CASE("What is off or hidden is passed by") {
        WayPage page;
        Button& low = page.Add("Low", 0.0f, 0.0f);
        Button& middle = page.Add("Middle", 0.0f, 100.0f);
        page.Add("High", 0.0f, 200.0f);
        SUBCASE("Off") { middle.IsEnabled = false; }
        SUBCASE("Hidden") { middle.IsShown = false; }
        SUBCASE("Only just turned off") {
            page.StartAt(low);
            middle.IsEnabled = false;
        }
        page.StartAt(low);
        CHECK(page.Go(Side::Top) == "High");

        middle.IsShown = true;
        middle.CanFocusWhenOff = true;
        page.RunFrame();
        CHECK(page.Go(Side::Bottom) == "Middle");
    }

    TEST_CASE("Straight ahead wins over one that is closer but beside the way") {
        WayPage page;
        Button& from = page.Add("From", 0.0f, 0.0f);
        page.Add("Beside", 120.0f, 100.0f);
        page.Add("Ahead", 400.0f, 0.0f);
        page.StartAt(from);
        CHECK(page.Go(Side::Right) == "Beside");

        page.Window.Clear();
        Button& again = page.Add("Again", 0.0f, 0.0f);
        page.Add("Beside", 120.0f, 200.0f);
        page.Add("Ahead", 400.0f, 0.0f);
        page.StartAt(again);
        CHECK(page.Go(Side::Right) == "Ahead");
    }

    TEST_CASE("From a wide one it goes to the one closest to its middle") {
        WayPage page;
        Button& wide = page.Add("Wide", 0.0f, 100.0f, 500.0f);
        page.Add("A", 0.0f, 0.0f);
        page.Add("B", 190.0f, 0.0f);
        page.Add("C", 400.0f, 0.0f);
        page.StartAt(wide);
        CHECK(page.Go(Side::Bottom) == "B");
        CHECK(page.Go(Side::Right) == "C");
        CHECK(page.Go(Side::Top) == "Wide");
        CHECK(page.Go(Side::Left) == "Wide");
    }

    TEST_CASE("With SetNext the game says which one, if that can be chosen") {
        FourInGrid page;
        page.TopLeft.SetNext(Side::Right, "LowRight");
        CHECK(page.Go(Side::Right) == "LowRight");
        CHECK(page.Go(Side::Left) == "LowLeft");

        page.StartAt(page.TopLeft);
        SUBCASE("Off") { page.LowRight.IsEnabled = false; }
        SUBCASE("Hidden") { page.LowRight.IsShown = false; }
        SUBCASE("Not there") {
            ErrorLog log;
            page.TopLeft.SetNext(Side::Right, "LowRihgt");
            page.Go(Side::Right);
            page.StartAt(page.TopLeft);
            page.Go(Side::Right);
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Did you mean LowRight?") != std::string::npos);
            page.StartAt(page.TopLeft);
        }
        CHECK(page.Go(Side::Right) == "TopRight");
    }

    TEST_CASE("With GoesAround on the parent it starts again at the other end") {
        WayPage page;
        Panel& list = page.Window.Add<Panel>();
        list.Width = list.Height = Size::Fill();
        Button& low = page.Add("Low", 0.0f, 0.0f, 100.0f, &list);
        page.Add("Middle", 0.0f, 100.0f, 100.0f, &list);
        page.Add("High", 0.0f, 200.0f, 100.0f, &list);
        page.StartAt(low);
        CHECK(page.Go(Side::Bottom) == "Low");

        list.GoesAround = true;
        CHECK(page.Go(Side::Bottom) == "High");
        CHECK(page.Go(Side::Top) == "Low");
        CHECK(page.Go(Side::Left) == "Low");
        CHECK(page.Go(Side::Right) == "Low");

        page.Add("Outside", 300.0f, 0.0f);
        page.RunFrame();
        CHECK(page.Go(Side::Right) == "Outside");
        CHECK(page.Go(Side::Right) == "Outside");
    }

    TEST_CASE("In a grid that goes around it stays in its row, and a row in a list hands on to the list") {
        FourInGrid page;
        page.Window.GoesAround = true;
        CHECK(page.Go(Side::Left) == "TopRight");
        CHECK(page.Go(Side::Top) == "LowRight");
        CHECK(page.Go(Side::Right) == "LowLeft");

        page.Window.Clear();
        Panel& row = page.Window.Add<Panel>();
        row.Place = Place::BottomLeft;
        row.Width = 400.0f;
        row.Height = 50.0f;
        row.GoesAround = true;
        page.Add("First", 0.0f, 0.0f, 100.0f, &row);
        Button& second = page.Add("Second", 200.0f, 0.0f, 100.0f, &row);
        page.Add("Above", 200.0f, 100.0f);
        page.StartAt(second);
        CHECK(page.Go(Side::Right) == "First");
        CHECK(page.Go(Side::Left) == "Second");
        CHECK(page.Go(Side::Bottom) == "Above");
    }
}
