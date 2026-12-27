#include <doctest/doctest.h>

#include <Thane.h>

#include "focused_page.h"

using namespace Thane;

TEST_SUITE("Keys on a screen") {
    TEST_CASE("A press counts at once, and looks pressed until it is let go") {
        ThreeButtons page;
        int clicks = 0;
        page.Low.OnClick = [&] { clicks++; };
        page.Window.GetFocus().Press();
        CHECK(clicks == 1);
        CHECK(page.Window.GetFocus().IsPressed(page.Low));
        page.Window.GetFocus().Release();
        CHECK(clicks == 1);
        CHECK_FALSE(page.Window.GetFocus().IsPressed(page.Low));

        page.Window.GetFocus().Press();
        SUBCASE("Its screen isn't the active one any more") { page.Window.GetFocus().SetActive(false); }
        SUBCASE("It goes") { page.Low.Remove(); }
        SUBCASE("It is turned off") {
            page.Low.IsEnabled = false;
            page.RunFrame();
        }
        CHECK(clicks == 2);
        CHECK_FALSE(page.Window.GetFocus().IsPressed(page.Low));
    }

    TEST_CASE("A key never presses the next button before that one was seen highlighted") {
        ThreeButtons page;
        int clicks = 0;
        page.Low.OnClick = [&] {
            clicks++;
            page.Low.IsEnabled = false;
        };
        page.Middle.OnClick = [&] { clicks += 10; };
        SUBCASE("In the same frame") { page.Window.GetFocus().Press(); }
        SUBCASE("In the frame after") {
            page.Window.GetFocus().Press();
            page.RunFrame();
        }
        SUBCASE("With the mouse on it") {
            page.MoveMouse(page.Low);
            page.Window.GetFocus().Press();
            page.MoveMouse(page.Low);
            page.RunFrame();
        }
        SUBCASE("Clicked with the mouse") {
            page.MoveMouse(page.Low);
            page.ClickedPage::Press();
            page.Release();
            page.RunFrame();
        }

        page.Window.GetFocus().Press();
        CHECK(clicks == 1);
        CHECK(page.IsHighlighted(page.Middle));
        page.RunFrame();
        page.RunFrame();
        page.Window.GetFocus().Press();
        CHECK(clicks == 11);
    }

    TEST_CASE("A press on nothing does nothing, and what is off can't be pressed") {
        FocusedPage page;
        page.RunFrame();
        page.Window.GetFocus().Press();

        int clicks = 0;
        Button& off = page.AddButton("Off", 0.0f, 0.0f);
        off.OnClick = [&] { clicks++; };
        off.CanFocusWhenOff = true;
        off.IsEnabled = false;
        page.RunFrame();
        page.RunFrame();
        page.Window.GetFocus().Press();
        CHECK(page.IsHighlighted(off));
        CHECK(clicks == 0);
        CHECK_FALSE(page.Window.GetFocus().IsPressed(off));

        page.MoveMouse(off);
        CHECK_FALSE(ScreenFocus::IsByKeys());
        CHECK(page.IsHighlighted(off));
    }

    TEST_CASE("A click may remove its button or close the screen") {
        ThreeButtons page;
        SUBCASE("The button") {
            page.Low.OnClick = [&] { page.Low.Remove(); };
            page.Window.GetFocus().Press();
            page.RunFrame();
            CHECK(page.GetFocused() == "Middle");
        }
        SUBCASE("The screen") {
            page.Low.OnClick = [&] { page.Window.Close(); };
            page.Window.GetFocus().Press();
            page.Window.GetFocus().Release();
            CHECK(page.GetFocused() == "");
        }
    }

    TEST_CASE("Mouse and keys in turn: the highlight stays where it was last") {
        ThreeButtons page;
        int clicks = 0;
        page.Low.OnClick = page.High.OnClick = [&] { clicks++; };
        ScreenFocus::UseMouse();
        CHECK_FALSE(page.IsHighlighted(page.Low));

        page.Window.GetFocus().Press();
        CHECK(clicks == 0);
        CHECK(page.IsHighlighted(page.Low));
        page.Window.GetFocus().Press();
        CHECK(clicks == 1);

        page.MoveMouse(page.High);
        CHECK(page.IsHighlighted(page.High));
        CHECK_FALSE(page.IsHighlighted(page.Low));
        page.Window.GetFocus().Press();
        CHECK(clicks == 2);
        CHECK(page.IsHighlighted(page.High));

        page.MoveMouse(page.Middle);
        page.PointAt(Vec2f(900.0f, 400.0f));
        CHECK_FALSE(page.IsHighlighted(page.Middle));
        page.Window.GetFocus().Press();
        CHECK(page.IsHighlighted(page.Middle));
        CHECK(clicks == 2);
    }

    TEST_CASE("After keys, a mouse that stands still leaves the highlight alone, also when a widget comes under it") {
        ThreeButtons page;
        page.PointAt(page.High);
        CHECK(page.IsHighlighted(page.Low));
        CHECK(page.GetFocused() == "Low");

        page.MoveMouse(page.High);
        CHECK(page.IsHighlighted(page.High));
        CHECK(page.GetFocused() == "High");
    }

    TEST_CASE("A press of the mouse takes over at once, and keys wait until it is let go") {
        ThreeButtons page;
        int clicks = 0;
        page.High.OnClick = [&] { clicks++; };
        page.PointAt(page.High);
        CHECK(ScreenFocus::IsByKeys());
        page.Press();
        CHECK(page.IsHighlighted(page.High));

        page.Window.GetFocus().Press();
        CHECK(clicks == 0);
        CHECK_FALSE(ScreenFocus::IsByKeys());
        page.Release();
        CHECK(clicks == 1);
    }

    TEST_CASE("The mouse on an arrow of a choice leaves the focus on the whole choice") {
        FocusedPage page;
        page.AddButton("Back", 0.0f, 0.0f);
        Choice& choice = page.Window.Add<Choice>("Quality");
        choice.SetName("Quality");
        choice.Options = { "Low", "High" };
        page.RunFrame();
        page.RunFrame();

        Button& arrow = page.Window.Get<Button>("ChoiceArrow1");
        page.MoveMouse(arrow);
        CHECK(page.IsHighlighted(arrow));
        CHECK(page.GetFocused() == "Quality");
        ScreenFocus::UseKeys();
        CHECK(page.IsHighlighted(choice));
        CHECK_FALSE(page.IsHighlighted(arrow));
    }
}
