#include <doctest/doctest.h>

#include <Thane.h>

#include "clicked_page.h"
#include "error_log.h"

using namespace Thane;

namespace {
    struct Seen : Button {
        using Button::Button;
        using Widget::GetLook;
    };

    struct ShopButton : Button {
        using Button::Button;

        int Updates = 0;

    protected:
        void OnUpdate(float seconds) override { Updates++; }
    };
}

TEST_SUITE("Button") {
    TEST_CASE("A click calls OnClick, and one that is off does nothing") {
        ClickedPage page;
        int clicks = 0;
        Button& button = page.Window.Add<Button>("Start");
        button.OnClick = [&] { clicks++; };
        page.RunFrame();
        page.Click(button);
        CHECK(clicks == 1);

        button.IsEnabled = false;
        page.Click(button);
        CHECK(clicks == 1);

        button.IsEnabled = true;
        button.OnClick = nullptr;
        page.Click(button);
        CHECK(clicks == 1);
    }

    TEST_CASE("Its words can be a function, and without any it is only as big as what is in it") {
        ClickedPage page;
        Text words = "Start";
        Button& button = page.Window.Add<Button>([&] { return words; });
        button.Padding = Vec2f();
        Panel& picture = button.Add<Panel>();
        picture.Width = picture.Height = 10.0f;
        page.RunFrame();
        const float withWords = button.GetBox().GetSize().X;
        CHECK(withWords > 10.0f + button.Gap);
        CHECK(picture.GetBox().Min.X > button.Gap);

        words = "Start again";
        page.RunFrame();
        CHECK(button.GetBox().GetSize().X > withWords);

        words = Text();
        page.RunFrame();
        CHECK(button.GetBox().GetSize() == Vec2f(10.0f, 10.0f));
    }

    TEST_CASE("One of the game with an OnUpdate of its own still has its words") {
        ClickedPage page;
        const Button& usual = page.Window.Add<Button>("Buy");
        const ShopButton& button = page.Window.Add<ShopButton>("Buy");
        page.RunFrame();
        CHECK(button.Updates > 0);
        CHECK(button.GetBox().GetSize() == usual.GetBox().GetSize());
    }

    TEST_CASE("In its click it can clear itself or the whole menu, and close the screen") {
        ClickedPage page;
        ErrorLog errors;
        Column& menu = page.Window.Add<Column>();
        Button& button = menu.Add<Button>("Start");
        page.RunFrame();
        bool isClicked = false;
        SUBCASE("Itself") { button.OnClick = [&] { button.Clear(); isClicked = true; }; }
        SUBCASE("The menu") { button.OnClick = [&] { menu.Clear(); menu.Add<Label>("Gone"); isClicked = true; }; }
        SUBCASE("The screen") { button.OnClick = [&] { page.Window.Close(); isClicked = true; }; }
        page.Click(button);
        page.RunFrame();
        CHECK(isClicked);
        CHECK(errors.Errors.empty());
    }

    TEST_CASE("The engine's style shows each state, and has no errors") {
        ClickedPage page;
        ErrorLog errors;
        Seen& button = page.Window.Add<Seen>("Start");
        page.RunFrame();
        const Vec4f usual = button.GetLook().Back.Color.value();

        page.PointAt(button);
        page.RunFrame();
        const Vec4f focused = button.GetLook().Back.Color.value();
        page.Press();
        page.RunFrame();
        const Vec4f pressed = button.GetLook().Back.Color.value();
        page.Release();
        button.IsEnabled = false;
        page.RunFrame();
        const Vec4f disabled = button.GetLook().Back.Color.value();

        CHECK_FALSE(focused == usual);
        CHECK_FALSE(pressed == usual);
        CHECK_FALSE(pressed == focused);
        CHECK_FALSE(disabled == usual);
        CHECK(errors.Errors.empty());
    }
}
