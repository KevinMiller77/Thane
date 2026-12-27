#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

#include "focused_page.h"

using namespace Thane;

namespace {
    struct ThreeButtons : FocusedPage {
        ThreeButtons() { RunFrame(); }

        Button& Low = AddButton("Low", 0.0f, 0.0f);
        Button& Middle = AddButton("Middle", 0.0f, 100.0f);
        Button& High = AddButton("High", 0.0f, 250.0f);
    };
}

TEST_SUITE("Focus on a screen") {
    TEST_CASE("The first one has it, or the one that says so") {
        FocusedPage page;
        page.Window.Add<Label>("Title");
        Button& first = page.AddButton("First", 0.0f, 0.0f);
        Button& second = page.AddButton("Second", 0.0f, 100.0f);
        SUBCASE("The first") {
            page.RunFrame();
            CHECK(page.GetFocused() == "First");
            CHECK(page.IsHighlighted(first));
            CHECK_FALSE(page.IsHighlighted(second));

            second.StartsFocused = true;
            page.RunFrame();
            CHECK(page.GetFocused() == "First");
        }
        SUBCASE("The one that says so") {
            second.StartsFocused = true;
            page.RunFrame();
            CHECK(page.GetFocused() == "Second");
        }
        SUBCASE("The one that says so is off") {
            second.StartsFocused = true;
            second.IsEnabled = false;
            page.RunFrame();
            CHECK(page.GetFocused() == "First");
        }
    }

    TEST_CASE("Without anything to choose nobody has it, and what comes later gets it") {
        FocusedPage page;
        page.Window.Add<Label>("Title");
        page.RunFrame();
        CHECK(page.GetFocused() == "");

        page.AddButton("Late", 0.0f, 0.0f);
        CHECK(page.GetFocused() == "");
        page.RunFrame();
        CHECK(page.GetFocused() == "Late");
    }

    TEST_CASE("When the one that has it goes, the nearest gets it") {
        ThreeButtons page;
        page.Middle.StartsFocused = true;
        page.Window.GetFocus().Remember(page.Middle);

        std::function<void()> bringBack = [] {};
        SUBCASE("Removed") { page.Middle.Remove(); }
        SUBCASE("Hidden") {
            page.Middle.IsShown = false;
            bringBack = [&] { page.Middle.IsShown = true; };
        }
        SUBCASE("Off") {
            page.Middle.IsEnabled = false;
            bringBack = [&] { page.Middle.IsEnabled = true; };
        }
        SUBCASE("Not to be seen") { page.Middle.Opacity = 0.0f; }

        page.Window.GetFocus().Refresh();
        CHECK(page.GetFocused() == "Low");
        page.RunFrame();
        CHECK(page.GetFocused() == "Low");

        bringBack();
        page.RunFrame();
        CHECK(page.GetFocused() == "Low");
    }

    TEST_CASE("When the whole part around it goes, the nearest outside gets it, and its place is kept while there is none") {
        FocusedPage page;
        Panel& part = page.Window.Add<Panel>();
        part.Width = part.Height = Size::Fill();
        page.AddButton("Far", 800.0f, 0.0f);
        page.AddButton("Near", 300.0f, 0.0f);
        page.AddButton("Inside", 0.0f, 0.0f, &part);
        page.RunFrame();
        CHECK(page.GetFocused() == "Inside");

        SUBCASE("Off") { part.IsEnabled = false; }
        SUBCASE("Hidden") { part.IsShown = false; }
        SUBCASE("Removed") { part.Remove(); }
        page.RunFrame();
        CHECK(page.GetFocused() == "Near");

        page.Window.Clear();
        page.RunFrame();
        CHECK(page.GetFocused() == "");
        page.AddButton("New far", 800.0f, 0.0f).StartsFocused = true;
        page.AddButton("New near", 250.0f, 0.0f);
        page.RunFrame();
        CHECK(page.GetFocused() == "New near");
    }

    TEST_CASE("What is off is reached if it says so") {
        FocusedPage page;
        Button& off = page.AddButton("Off", 0.0f, 0.0f);
        off.IsEnabled = false;
        off.CanFocusWhenOff = true;
        page.AddButton("On", 0.0f, 100.0f);
        page.RunFrame();
        CHECK(page.GetFocused() == "Off");
    }

    TEST_CASE("Only the active screen shows it, and each remembers its own") {
        ThreeButtons menu;
        menu.Window.GetFocus().Remember(menu.High);
        menu.Window.GetFocus().SetActive(false);
        menu.RunFrame();
        CHECK_FALSE(menu.IsHighlighted(menu.High));

        ThreeButtons question;
        CHECK(question.IsHighlighted(question.Low));
        question.Window.GetFocus().SetActive(false);
        menu.Window.GetFocus().SetActive(true);
        CHECK(menu.IsHighlighted(menu.High));
        CHECK_FALSE(question.IsHighlighted(question.Low));
    }

    TEST_CASE("There is one highlight, that of the mouse or that of the keys") {
        ThreeButtons page;
        page.PointAt(page.High);
        CHECK(page.IsHighlighted(page.Low));
        CHECK_FALSE(page.IsHighlighted(page.High));

        ScreenFocus::UseMouse();
        CHECK_FALSE(page.IsHighlighted(page.Low));
        CHECK(page.IsHighlighted(page.High));
        page.PointAt(Vec2f(900.0f, 400.0f));
        CHECK_FALSE(page.IsHighlighted(page.High));
    }
}
