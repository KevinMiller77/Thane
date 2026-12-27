#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>
#include <UI/HeldKey.h>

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
            HeldKey::LetGo();
            RunFrame();
            RunFrame();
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

    TEST_CASE("Between pixels too, where the middle of a box rounds to one ahead of itself") {
        for (float left : { 26.74f, 27.85f, 30.07f, 31.18f }) {
            WayPage page;
            page.Add("First", left, left, 77.77f);
            page.Add("Beside", left + 100.0f, left, 77.77f);
            page.RunFrame();
            CHECK(page.Go(Side::Right) == "Beside");
            CHECK(page.Go(Side::Left) == "First");
        }
    }

    TEST_CASE("The first key after the mouse only shows the highlight") {
        FourInGrid page;
        page.UseMouse();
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
        CHECK(page.Go(Side::Right) == "Ahead");
        CHECK(page.Go(Side::Left) == "From");
        CHECK(page.Go(Side::Top) == "Beside");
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

    TEST_CASE("Of buttons as wide as their words, left and right never lead to another row, also when it goes around") {
        FocusedPage page;
        Column& menu = page.Window.Add<Column>();
        SUBCASE("With a gap") { menu.Gap = 10.0f; }
        SUBCASE("Without one") {}
        SUBCASE("In the middle") { menu.Align = Align::Center; }
        menu.GoesAround = true;
        menu.Add<Button>("Go on with the game").SetName("Wide");
        menu.Add<Button>("Exit").SetName("Narrow");
        page.RunFrame();

        ScreenFocus& focus = page.Window.GetFocus();
        focus.Move(Side::Bottom);
        for (Side side : { Side::Left, Side::Right }) {
            focus.Move(side);
            CHECK(page.GetFocused() == "Narrow");
        }
        focus.Move(Side::Bottom);
        CHECK(page.GetFocused() == "Wide");
        focus.Move(Side::Right);
        CHECK(page.GetFocused() == "Wide");
    }

    TEST_CASE("In a row of uneven heights that goes around, up and down stay on the same one") {
        WayPage page;
        page.Window.GoesAround = true;
        page.Add("High", 0.0f, 0.0f).Height = 200.0f;
        Button& low = page.Add("Low", 120.0f, 0.0f);
        page.StartAt(low);
        CHECK(page.Go(Side::Top) == "Low");
        CHECK(page.Go(Side::Bottom) == "Low");
        CHECK(page.Go(Side::Right) == "High");
    }

    TEST_CASE("At the end of a last row that isn't full it goes around, and else to the closest one") {
        WayPage page;
        for (int i = 0; i < 10; i++)
            page.Add(std::to_string(i), (i % 4) * 110.0f, 200.0f - (i / 4) * 60.0f);
        page.StartAt(page.Window.Get<Button>("9"));
        SUBCASE("Around") {
            page.Window.GoesAround = true;
            CHECK(page.Go(Side::Right) == "8");
            page.StartAt(page.Window.Get<Button>("7"));
            CHECK(page.Go(Side::Bottom) == "3");
        }
        SUBCASE("The closest one") {
            CHECK(page.Go(Side::Right) == "6");
            page.StartAt(page.Window.Get<Button>("7"));
            CHECK(page.Go(Side::Bottom) == "9");
        }
    }

    TEST_CASE("Cards in a hand overlap, and each is reached in both directions") {
        float distance = 40.0f, width = 100.0f;
        SUBCASE("More than half") {}
        SUBCASE("Exactly half") { distance = 50.0f; }
        SUBCASE("Exactly two thirds") { width = 120.0f; }
        WayPage page;
        for (int i = 0; i < 6; i++)
            page.Add(std::to_string(i), i * distance, 0.0f, width);
        page.StartAt(page.Window.Get<Button>("0"));
        for (const char* card : { "1", "2", "3", "4", "5", "5" })
            CHECK(page.Go(Side::Right) == card);
        for (const char* card : { "4", "3", "2", "1", "0", "0" })
            CHECK(page.Go(Side::Left) == card);
        page.Window.GoesAround = true;
        CHECK(page.Go(Side::Left) == "5");
        CHECK(page.Go(Side::Right) == "0");
    }

    TEST_CASE("In a row right below, the one straight ahead wins over a lower one that is only partly there") {
        WayPage page;
        Button& from = page.Add("From", 0.0f, 100.0f);
        page.Add("High", 0.0f, 0.0f).Height = 100.0f;
        page.Add("Low", 90.0f, 50.0f).Height = 50.0f;
        page.StartAt(from);
        CHECK(page.Go(Side::Bottom) == "High");
    }

    TEST_CASE("SetNext with the name of something that can't have the focus is an error, once") {
        FourInGrid page;
        page.Window.Add<Label>("Words").SetName("Words");
        page.TopLeft.SetNext(Side::Right, "Words");
        ErrorLog log;
        CHECK(page.Go(Side::Right) == "TopRight");
        page.StartAt(page.TopLeft);
        page.Go(Side::Right);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("a Label can't have the focus") != std::string::npos);
    }
}
