#include <doctest/doctest.h>

#include <limits>
#include <string>

#include <Thane.h>

#include "app_frame.h"
#include "error_log.h"
#include "focused_page.h"

#ifdef THN_PLATFORM_MACOS
#include "drawn_picture.h"
#endif

using namespace Thane;

namespace {
    constexpr float s_Low = -100.0f;

    struct Page : FocusedPage {
        Page() {
            Window.Opening = { .Seconds = 1.0f, .Offset = { 0.0f, s_Low }, .Opacity = 0.0f };
            Play.OnClick = [this] { Presses++; };
        }

        void RunFrame(float seconds) {
            Window.Update(seconds);
            Window.LayOut({ 1000.0f, 500.0f });
        }

        float GetBottom() const { return Play.GetBox().Min.Y; }

        Button& Play = AddButton("Play", 0.0f, 200.0f);
        int Presses = 0;
    };
}

TEST_SUITE("Opening of a screen") {
    TEST_CASE("It comes from its offset to its place, in its time and with its ease") {
        Page page;
        SUBCASE("Linear") {
            page.RunFrame(0.25f);
            CHECK(page.GetBottom() == 100.0f);
            page.RunFrame(0.25f);
            CHECK(page.GetBottom() == 125.0f);
        }
        SUBCASE("Eased") {
            page.Window.Opening.Ease = Ease::InQuad;
            page.RunFrame(0.0f);
            page.RunFrame(0.5f);
            CHECK(page.GetBottom() == 125.0f);
        }
        SUBCASE("With an Offset of its own") {
            page.Window.Offset = { 0.0f, 10.0f };
            page.RunFrame(0.0f);
            page.RunFrame(0.5f);
            CHECK(page.GetBottom() == 160.0f);
        }

        page.RunFrame(1.0f);
        CHECK(page.GetBottom() == 200.0f + page.Window.Offset.Y);
        CHECK(page.Window.Opacity == 1.0f);
    }

    TEST_CASE("A press while it opens counts, where the button is seen then") {
        Page page;
        page.RunFrame(0.0f);
        page.RunFrame(0.5f);
        REQUIRE(page.GetBottom() == 150.0f);

        page.Click(Vec2f(50.0f, 160.0f));
        CHECK(page.Presses == 1);
        page.Click(Vec2f(50.0f, 240.0f));
        CHECK(page.Presses == 1);
    }

    TEST_CASE("A button that moves on between press and release is still pressed, wherever the mouse stands") {
        Page page;
        page.Window.Opening.Offset = { 400.0f, 0.0f };
        page.RunFrame(0.0f);
        page.RunFrame(0.25f);

        const Vec2f place = { 310.0f, 220.0f };
        page.PointAt(place);
        page.Press();
        page.RunFrame(0.5f);
        REQUIRE_FALSE(page.Play.GetBox().Contains(place));

        SUBCASE("It stands still") {
            page.PointAt(place);
            CHECK(page.Window.GetMouse().IsPressed(page.Play));
            page.Release();
            CHECK(page.Presses == 1);
        }
        SUBCASE("It goes along") {
            page.PointAt(page.Play);
            page.Release();
            CHECK(page.Presses == 1);
        }
        SUBCASE("It went off the button") {
            page.PointAt(place + Vec2f(0.0f, 60.0f));
            CHECK_FALSE(page.Window.GetMouse().IsPressed(page.Play));
            page.Release();
            CHECK(page.Presses == 0);
        }
        SUBCASE("It is there") {
            page.RunFrame(5.0f);
            page.PointAt(place);
            page.Release();
            CHECK(page.Presses == 1);
        }
    }

    TEST_CASE("A slider that is held while its screen opens changes only when the mouse moves") {
        Page page;
        page.Window.Opening.Offset = { 400.0f, 0.0f };
        page.Window.Opening.Ease = Ease::OutQuad;
        Slider& volume = page.Window.Add<Slider>();
        volume.Value = 0.33f;
        page.RunFrame(0.0f);
        page.RunFrame(0.1f);

        const AABB2D bar = page.Window.Get<Widget>("SliderBar").GetBox(), knob = page.Window.Get<Widget>("SliderKnob").GetBox();
        const float width = bar.GetSize().X;
        Vec2f mouse = (bar.Min + bar.Max) * 0.5f;
        float value = 0.5f;
        SUBCASE("On its bar") {}
        SUBCASE("On its knob") {
            mouse = (knob.Min + knob.Max) * 0.5f + Vec2f(2.0f, 0.0f);
            value = 0.33f;
        }

        int changes = 0;
        volume.OnChange = [&](float) { changes++; };
        page.PointAt(mouse);
        page.Press();
        const int byPress = changes;
        for (int i = 0; i < 12; i++) {
            page.RunFrame(0.1f);
            page.PointAt(mouse);
        }
        CHECK(changes == byPress);
        CHECK(volume.Value.Get() == doctest::Approx(value));

        page.PointAt(mouse + Vec2f(width * 0.25f, 0.0f));
        CHECK(changes == byPress + 1);
        CHECK(volume.Value.Get() == doctest::Approx(value + 0.25f).epsilon(0.02f));
    }

    TEST_CASE("A scroll bar that is held while its screen opens stays where it is") {
        Page page;
        page.Window.Opening.Offset = { 0.0f, -300.0f };
        Scroll& scroll = page.Window.Add<Scroll>();
        scroll.Width = scroll.Height = 100.0f;
        scroll.Add<Panel>().Height = 1000.0f;
        page.RunFrame(0.0f);
        page.RunFrame(0.0f);
        page.RunFrame(0.1f);

        const AABB2D bar = page.Window.Get<Widget>("ScrollBar1").GetBox();
        page.PointAt((bar.Min + bar.Max) * 0.5f);
        page.Press();
        const float scrolled = scroll.GetScrolled().Y;
        REQUIRE(scrolled > 0.0f);
        for (int i = 0; i < 12; i++) {
            page.RunFrame(0.1f);
            page.PointAt((bar.Min + bar.Max) * 0.5f);
        }
        CHECK(scroll.GetScrolled().Y == doctest::Approx(scrolled));
    }

    TEST_CASE("The focus is there from the start, also while nothing is seen yet") {
        Page page;
        page.FocusedPage::RunFrame();
        CHECK(page.GetFocused() == "Play");
        CHECK(page.IsHighlighted(page.Play));
    }

    TEST_CASE("It waits until the screen is shown, and isn't there twice") {
        Page page;
        bool isShown = false;
        page.Window.IsShown = [&] { return isShown; };
        page.RunFrame(5.0f);
        isShown = true;
        page.RunFrame(0.25f);
        CHECK(page.GetBottom() == 100.0f);

        page.RunFrame(5.0f);
        isShown = false;
        page.RunFrame(1.0f);
        isShown = true;
        page.RunFrame(0.25f);
        CHECK(page.GetBottom() == 200.0f);
    }

    TEST_CASE("In a pause it stands still, and with UsesAppTime it goes on") {
        ScreenList list;
        Screen& hud = list.Add("Hud");
        hud.Opening = { .Seconds = 1.0f, .Offset = { 0.0f, s_Low } };
        Button& play = hud.Add<Button>();
        play.Place = Place::BottomLeft;
        SUBCASE("Of the scene") { hud.UsesAppTime = false; }
        SUBCASE("Of the app") { hud.UsesAppTime = true; }

        list.Update(0.0f, 0.0f, false);
        list.LayOut({ 1920.0f, 1080.0f });
        list.Update(0.5f, 0.5f, true);
        list.LayOut({ 1920.0f, 1080.0f });
        CHECK(play.GetBox().Min.Y == (hud.UsesAppTime ? -50.0f : -100.0f));
    }

    TEST_CASE("A time that is none is an error, and the screen is there at once") {
        for (float seconds : { -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() }) {
            CAPTURE(seconds);
            ErrorLog log;
            Page page;
            page.Window.Opening.Seconds = seconds;
            page.RunFrame(0.0f);
            page.RunFrame(0.0f);
            CHECK(page.GetBottom() == 200.0f);
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Opening of Screen takes") != std::string::npos);
        }
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("Its opacity goes over too, on top of the one the game has set") {
        if (!DrawnPicture::CanDraw())
            return;

        Screen screen;
        screen.Opening = { .Seconds = 1.0f, .Opacity = 0.0f };
        screen.Opacity = 0.5f;
        screen.Back.Color = Vec4f(1.0f);
        for (float seconds : { 0.0f, 0.5f }) {
            screen.Update(seconds);
            screen.LayOut({ 8.0f, 8.0f });
        }

        const auto draw = [&] {
            DrawnPicture picture(8, 8, [&] { screen.Draw(1.0f); });
            return picture.GetColor(4, 4).X;
        };
        CHECK(draw() == doctest::Approx(0.25f).epsilon(0.02f));
        screen.Update(1.0f);
        CHECK(draw() == doctest::Approx(0.5f).epsilon(0.02f));
    }
#endif
}
