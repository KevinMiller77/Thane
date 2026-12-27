#include <doctest/doctest.h>

#include <Thane.h>

#include "played_page.h"

using namespace Thane;

TEST_SUITE("Keys on a screen") {
    TEST_CASE("A press counts at once, and looks pressed until it is let go") {
        PlayedButtons page;
        int clicks = 0;
        page.Low.OnClick = [&] { clicks++; };
        page.HoldKey(KeyCode::Enter);
        CHECK(clicks == 1);
        CHECK(page.IsPressedByKey(page.Low));
        page.LetGoOfKey(KeyCode::Enter);
        CHECK(clicks == 1);
        CHECK_FALSE(page.IsPressedByKey(page.Low));

        page.HoldKey(KeyCode::Enter);
        SUBCASE("Another screen has the keys") { page.OpenQuestion(); }
        SUBCASE("It goes") { page.Low.Remove(); }
        SUBCASE("It is turned off") {
            page.Low.IsEnabled = false;
            page.RunFrame();
        }
        CHECK(clicks == 2);
        CHECK_FALSE(page.IsPressedByKey(page.Low));
    }

    TEST_CASE("A key never presses the next button before that one was seen highlighted") {
        PlayedButtons page;
        int clicks = 0;
        page.Low.OnClick = [&] {
            clicks++;
            page.Low.IsEnabled = false;
        };
        page.Middle.OnClick = [&] { clicks += 10; };
        SUBCASE("In the same frame") { page.PressAgainBeforeFrame(KeyCode::Enter); }
        SUBCASE("In the frame after") { page.HoldKey(KeyCode::Enter); }
        SUBCASE("With the mouse on it") {
            page.MoveMouse(page.Low);
            page.HoldKey(KeyCode::Enter);
        }
        SUBCASE("Clicked with the mouse") {
            page.MoveMouse(page.Low);
            page.PressMouse();
            page.ReleaseMouse();
        }

        page.PressAgainBeforeFrame(KeyCode::Enter);
        page.RunFrame();
        CHECK(clicks == 1);
        CHECK(page.IsHighlighted(page.Middle));
        page.LetGoOfKey(KeyCode::Enter);
        page.HoldKey(KeyCode::Enter);
        CHECK(clicks == 11);
    }

    TEST_CASE("A press on nothing does nothing, and what is off can't be pressed") {
        PlayedPage page;
        page.RunFrame(2);
        page.PressKey(KeyCode::Enter);

        int clicks = 0;
        Button& off = page.AddButton("Off", 0.0f, 0.0f);
        off.OnClick = [&] { clicks++; };
        off.CanFocusWhenOff = true;
        off.IsEnabled = false;
        page.RunFrame(2);
        page.HoldKey(KeyCode::Enter);
        CHECK(page.IsHighlighted(off));
        CHECK(clicks == 0);
        CHECK_FALSE(page.IsPressedByKey(off));

        page.MoveMouse(off);
        CHECK(page.IsHighlighted(off));
    }

    TEST_CASE("A click may remove its button or close the screen") {
        PlayedButtons page;
        SUBCASE("The button") {
            page.Low.OnClick = [&] { page.Low.Remove(); };
            page.HoldKey(KeyCode::Enter);
            CHECK(page.GetFocused() == "Middle");
        }
        SUBCASE("The screen") {
            page.Low.OnClick = [&] { page.Window.Close(); };
            page.PressKey(KeyCode::Enter);
            CHECK(page.GetFocused() == "");
        }
    }

    TEST_CASE("Mouse and keys in turn: the highlight stays where it was last") {
        PlayedButtons page;
        int clicks = 0;
        page.Low.OnClick = page.High.OnClick = [&] { clicks++; };
        page.MoveMouse(page.Low);
        page.MoveMouseAway();
        CHECK_FALSE(page.IsHighlighted(page.Low));

        page.PressKey(KeyCode::Enter);
        CHECK(clicks == 0);
        CHECK(page.IsHighlighted(page.Low));
        page.PressKey(KeyCode::Enter);
        CHECK(clicks == 1);

        page.MoveMouse(page.High);
        CHECK(page.IsHighlighted(page.High));
        CHECK_FALSE(page.IsHighlighted(page.Low));
        page.PressKey(KeyCode::Enter);
        CHECK(clicks == 2);
        CHECK(page.IsHighlighted(page.High));

        page.MoveMouse(page.Middle);
        page.MoveMouseAway();
        CHECK_FALSE(page.IsHighlighted(page.Middle));
        page.PressKey(KeyCode::Enter);
        CHECK(page.IsHighlighted(page.Middle));
        CHECK(clicks == 2);
    }

    TEST_CASE("After keys, a mouse that stands still leaves the highlight alone, also when a widget comes under it") {
        PlayedButtons page;
        page.High.IsShown = false;
        page.MoveMouse(page.High);
        page.High.IsShown = true;
        page.RunFrame(2);
        CHECK(page.IsHighlighted(page.Low));
        CHECK(page.GetFocused() == "Low");

        page.MoveMouse(page.High.GetBox().Min + Vec2f(5.0f, 5.0f));
        CHECK(page.IsHighlighted(page.High));
        CHECK(page.GetFocused() == "High");
    }

    TEST_CASE("A press of the mouse takes over at once, and keys wait until it is let go") {
        PlayedButtons page;
        int clicks = 0;
        page.High.OnClick = [&] { clicks++; };
        page.High.IsShown = false;
        page.MoveMouse(page.High);
        page.High.IsShown = true;
        page.RunFrame(2);
        CHECK(page.IsHighlighted(page.Low));
        page.PressMouse();
        CHECK(page.IsHighlighted(page.High));

        page.PressKey(KeyCode::Enter);
        CHECK(clicks == 0);
        CHECK(page.IsHighlighted(page.High));
        page.ReleaseMouse();
        CHECK(clicks == 1);
    }

    TEST_CASE("The mouse on an arrow of a choice leaves the focus on the whole choice") {
        PlayedPage page;
        page.AddButton("Back", 0.0f, 0.0f);
        Choice& choice = page.Window.Add<Choice>("Quality");
        choice.SetName("Quality");
        choice.Options = { "Low", "High" };
        page.RunFrame(2);

        Button& arrow = page.Window.Get<Button>("ChoiceArrow1");
        page.MoveMouse(arrow);
        CHECK(page.IsHighlighted(arrow));
        CHECK(page.GetFocused() == "Quality");
        page.PressKey(KeyCode::Right);
        CHECK(page.IsHighlighted(choice));
        CHECK_FALSE(page.IsHighlighted(arrow));
        CHECK(choice.GetChosen() == 1);
    }
}
