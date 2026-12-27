#include <doctest/doctest.h>

#include <vector>

#include <Thane.h>

#include "clicked_page.h"
#include "drawn_picture.h"
#include "played_script.h"

using namespace Thane;

namespace {
    struct Switch : Toggle {
        using Toggle::Toggle;
        using Widget::GetLook;
    };
}

TEST_SUITE("Toggle") {
    TEST_CASE("Each click turns it on or off, and tells the game") {
        ClickedPage page;
        std::vector<bool> told;
        Switch& toggle = page.Window.Add<Switch>("Sound");
        toggle.OnChange = [&](bool isOn) { told.push_back(isOn); };
        page.RunFrame();
        page.Click(toggle);
        CHECK(toggle.Value.Get());
        page.Click(toggle);
        CHECK_FALSE(toggle.Value.Get());
        CHECK(told == std::vector<bool> { true, false });
    }

    TEST_CASE("With a function for its value it shows what the game says") {
        ClickedPage page;
        bool isOn = false, canChange = true;
        Switch& toggle = page.Window.Add<Switch>("Sound");
        toggle.Value = [&] { return isOn; };
        toggle.OnChange = [&](bool wanted) { isOn = canChange ? wanted : isOn; };
        page.RunFrame();
        page.Click(toggle);
        CHECK(toggle.Value.Get());

        canChange = false;
        page.Click(toggle);
        CHECK(toggle.Value.Get());

        isOn = false;
        page.RunFrame();
        CHECK_FALSE(toggle.Value.Get());
    }

    TEST_CASE("Without the script that answers for its value a click changes nothing") {
        ClickedPage page;
        int changes = 0;
        Switch& toggle = page.Window.Add<Switch>("Sound");
        toggle.OnChange = [&](bool) { changes++; };
        PlayedScript player;
        player.Run([&] { toggle.Value = [] { return true; }; });
        page.RunFrame();
        page.Click(toggle);
        CHECK(changes == 1);

        player.Remove();
        page.RunFrame();
        page.Click(toggle);
        CHECK(toggle.Value.Get());
        CHECK(changes == 1);
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, its mark is there only while it is on") {
        if (!DrawnPicture::CanDraw())
            return;

        const Vec4f red = { 1.0f, 0.0f, 0.0f, 1.0f }, black = { 0.0f, 0.0f, 0.0f, 1.0f };
        for (bool isOn : { false, true }) {
            CAPTURE(isOn);
            DrawnPicture picture(8, 8, [&] {
                Look none, mark;
                none.Padding = mark.Padding = Vec2f();
                mark.Back.Color = black;
                mark.Fill.Color = red;
                mark.Size = { 8.0f, 8.0f };
                Screen screen;
                screen.Style = CreateRef<UIStyle>();
                screen.Style.Get()->SetLook("Toggle", none);
                screen.Style.Get()->SetLook("ToggleMark", mark);
                screen.Add<Toggle>().Value = isOn;

                screen.Update(0.0f);
                screen.LayOut({ 8.0f, 8.0f });
                screen.Draw(1.0f);
            });
            CHECK(picture.GetColor(4, 4) == (isOn ? red : black));
        }
    }
#endif

    TEST_CASE("While it is on it has the look Chosen") {
        ClickedPage page;
        Look look;
        look.TextSize = 10.0f;
        look.Chosen.TextSize = 20.0f;
        page.Window.Style = CreateRef<UIStyle>();
        page.Window.Style.Get()->SetLook("Toggle", look);
        Switch& toggle = page.Window.Add<Switch>("Sound");
        page.RunFrame();
        CHECK(toggle.GetLook().TextSize == 10.0f);

        toggle.Value = true;
        page.RunFrame();
        CHECK(toggle.GetLook().TextSize == 20.0f);
    }
}
