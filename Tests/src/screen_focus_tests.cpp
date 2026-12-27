#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

#include "played_page.h"

using namespace Thane;

TEST_SUITE("Focus on a screen") {
    TEST_CASE("The first one has it, or the one that says so") {
        PlayedPage page;
        page.Window.Add<Label>("Title");
        Button& first = page.AddButton("First", 0.0f, 0.0f);
        Button& second = page.AddButton("Second", 0.0f, 100.0f);
        SUBCASE("The first") {
            page.RunFrame(2);
            CHECK(page.GetFocused() == "First");
            CHECK(page.IsHighlighted(first));
            CHECK_FALSE(page.IsHighlighted(second));

            second.StartsFocused = true;
            page.RunFrame();
            CHECK(page.GetFocused() == "First");
        }
        SUBCASE("The one that says so") {
            second.StartsFocused = true;
            page.RunFrame(2);
            CHECK(page.GetFocused() == "Second");
        }
        SUBCASE("The one that says so is off") {
            second.StartsFocused = true;
            second.IsEnabled = false;
            page.RunFrame(2);
            CHECK(page.GetFocused() == "First");
        }
    }

    TEST_CASE("Without anything to choose nobody has it, and what comes later gets it") {
        PlayedPage page;
        page.Window.Add<Label>("Title");
        page.RunFrame(2);
        CHECK(page.GetFocused() == "");

        page.AddButton("Late", 0.0f, 0.0f);
        CHECK(page.GetFocused() == "");
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Late");
    }

    TEST_CASE("When the one that has it goes, the nearest gets it") {
        PlayedButtons page;
        page.Middle.StartsFocused = true;
        page.PressKey(KeyCode::Up);
        CHECK(page.GetFocused() == "Middle");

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

        page.RunFrame();
        CHECK(page.GetFocused() == "Low");
        bringBack();
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Low");
    }

    TEST_CASE("When the whole part around it goes, the nearest outside gets it, and its place is kept while there is none") {
        PlayedPage page;
        Panel& part = page.Window.Add<Panel>();
        part.Width = part.Height = Size::Fill();
        page.AddButton("Far", 800.0f, 0.0f);
        page.AddButton("Near", 300.0f, 0.0f);
        page.AddButton("Inside", 0.0f, 0.0f, &part);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Inside");

        SUBCASE("Off") { part.IsEnabled = false; }
        SUBCASE("Hidden") { part.IsShown = false; }
        SUBCASE("Removed") { part.Remove(); }
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Near");

        page.Window.Clear();
        page.RunFrame(2);
        CHECK(page.GetFocused() == "");
        page.AddButton("New far", 800.0f, 0.0f).StartsFocused = true;
        page.AddButton("New near", 250.0f, 0.0f);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "New near");
    }

    TEST_CASE("What is off is reached if it says so") {
        PlayedPage page;
        Button& off = page.AddButton("Off", 0.0f, 0.0f);
        off.IsEnabled = false;
        off.CanFocusWhenOff = true;
        page.AddButton("On", 0.0f, 100.0f);
        page.RunFrame(2);
        CHECK(page.GetFocused() == "Off");
    }

    TEST_CASE("Only the screen with the keys shows it, and each remembers its own") {
        PlayedButtons page;
        page.PressKey(KeyCode::Up);
        page.PressKey(KeyCode::Up);
        CHECK(page.IsHighlighted(page.High));

        Screen& question = page.OpenQuestion();
        CHECK_FALSE(page.IsHighlighted(page.High));
        CHECK(page.HasHighlight(question, "Yes"));

        question.Close();
        page.RunFrame(2);
        CHECK(page.IsHighlighted(page.High));
    }

    TEST_CASE("There is one highlight, that of the mouse or that of the keys") {
        PlayedButtons page;
        CHECK(page.IsHighlighted(page.Low));
        page.MoveMouse(page.High);
        CHECK_FALSE(page.IsHighlighted(page.Low));
        CHECK(page.IsHighlighted(page.High));
        page.MoveMouseAway();
        CHECK_FALSE(page.IsHighlighted(page.High));
    }
}
