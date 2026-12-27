#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

#include "drawn_picture.h"

using namespace Thane;

namespace {
    struct Drawn {
        std::string Name;
        AABB2D Box;
        float Opacity = 0.0f;
    };

    std::vector<Drawn> s_Drawn;

    struct Mark : Widget {
        explicit Mark(const Vec2f& size = {}) {
            Width = size.X;
            Height = size.Y;
        }

        std::function<void()> WhenDrawn;

    protected:
        void OnDraw(const AABB2D& box) override {
            s_Drawn.push_back({ GetName(), box, Renderer2D::GetOpacity() });
            if (WhenDrawn)
                WhenDrawn();
        }
    };

    std::vector<Drawn> DrawScreen(Screen& screen, float realPixelsPerUIPixel = 1.0f) {
        screen.Update(0.0f);
        screen.LayOut({ 100.0f, 100.0f });
        screen.Draw(realPixelsPerUIPixel);

        return std::exchange(s_Drawn, {});
    }
}

TEST_SUITE("Widget drawing") {
    TEST_CASE("A widget is drawn before what is in it, and a later one over an earlier one") {
        Screen screen;
        Mark& first = screen.Add<Mark>(Vec2f(50.0f, 50.0f));
        first.SetName("First");
        first.Add<Mark>().SetName("Inside");
        screen.Add<Mark>().SetName("Second");
        screen.Add<Mark>().IsShown = false;

        std::vector<Drawn> drawn = DrawScreen(screen);
        REQUIRE(drawn.size() == 3);
        CHECK(drawn[0].Name == "First");
        CHECK(drawn[1].Name == "Inside");
        CHECK(drawn[2].Name == "Second");
    }

    TEST_CASE("Opacity counts for all that is in a widget, and takes no room away") {
        Screen screen;
        Column& column = screen.Add<Column>();
        Mark& gone = column.Add<Mark>(Vec2f(50.0f, 20.0f));
        gone.Opacity = 0.0f;
        gone.Add<Mark>();

        Mark& half = column.Add<Mark>(Vec2f(50.0f, 20.0f));
        half.Opacity = 0.5f;
        half.Add<Mark>().Opacity = 0.5f;
        column.Add<Mark>().Opacity = 7.0f;

        std::vector<Drawn> drawn = DrawScreen(screen);
        REQUIRE(drawn.size() == 3);
        CHECK(drawn[0].Box.Max.Y == 80.0f);
        CHECK(drawn[0].Opacity == 0.5f);
        CHECK(drawn[1].Opacity == 0.25f);
        CHECK(drawn[2].Opacity == 1.0f);
        CHECK(Renderer2D::GetOpacity() == 1.0f);
    }

    TEST_CASE("It is drawn on whole real pixels, inside its padding, while its box stays exact") {
        Screen screen;
        Mark& mark = screen.Add<Mark>(Vec2f(11.0f, 10.0f));
        mark.Place = Place::Center;
        mark.Padding = 1.0f;

        CHECK(DrawScreen(screen, 1.0f)[0].Box.Min.X == 46.0f);
        CHECK(mark.GetBox().Min.X == 44.5f);

        CHECK(DrawScreen(screen, 2.0f)[0].Box.Min.X == 45.5f);
        const AABB2D box = DrawScreen(screen, 1.5f)[0].Box;
        CHECK(box.Min.X == doctest::Approx(69.0f / 1.5f));
        CHECK(box.Min.Y == doctest::Approx(70.0f / 1.5f));
        CHECK(box.Max.X == doctest::Approx(81.0f / 1.5f));
        CHECK(box.Max.Y == doctest::Approx(81.0f / 1.5f));
    }

    TEST_CASE("What is thinner than a real pixel is still there, wherever it lies") {
        Screen screen;
        Mark& line = screen.Add<Mark>(Vec2f(30.0f, 1.0f));
        Mark& nothing = screen.Add<Mark>(Vec2f(30.0f, 0.0f));
        for (float y : { 0.0f, 1.0f, 2.0f, 2.3f }) {
            CAPTURE(y);
            line.Offset = nothing.Offset = { 0.0f, y };
            const std::vector<Drawn> drawn = DrawScreen(screen, 2.0f / 3.0f);
            CHECK(drawn[0].Box.GetSize().Y == doctest::Approx(1.5f));
            CHECK(drawn[1].Box.GetSize().Y == 0.0f);
        }
    }

    TEST_CASE("A frame is as wide on one side as on the other, and leaves something inside") {
        Screen screen;
        Mark& mark = screen.Add<Mark>(Vec2f(20.0f, 20.0f));
        for (float padding : { 0.2f, 1.0f, 3.0f }) {
            for (float scale : { 0.667f, 1.0f, 1.5f, 2.25f, 3.0f }) {
                CAPTURE(padding);
                CAPTURE(scale);
                mark.Padding = 0.0f;
                const AABB2D outside = DrawScreen(screen, scale)[0].Box;
                mark.Padding = padding;
                const AABB2D inside = DrawScreen(screen, scale)[0].Box;

                const float side = (inside.Min.X - outside.Min.X) * scale;
                CHECK(side == doctest::Approx(std::max(std::round(padding * scale), 1.0f)));
                CHECK((outside.Max.X - inside.Max.X) * scale == doctest::Approx(side));
                CHECK((inside.Min.Y - outside.Min.Y) * scale == doctest::Approx(side));
                CHECK((outside.Max.Y - inside.Max.Y) * scale == doctest::Approx(side));
            }
        }

        mark.Width = mark.Height = 3.0f;
        mark.Padding = 1.0f;
        CHECK(DrawScreen(screen, 0.667f)[0].Box.GetSize().X * 0.667f == doctest::Approx(1.0f));
        mark.Padding = 5.0f;
        CHECK(DrawScreen(screen, 0.667f)[0].Box.GetSize().X == 0.0f);
    }

    TEST_CASE("What OnDraw adds or shows waits for its place, and what it removes does no harm") {
        Screen screen;
        Mark& first = screen.Add<Mark>();
        Mark& hidden = first.Add<Mark>();
        hidden.IsShown = false;
        Mark& removed = screen.Add<Mark>();
        removed.Add<Mark>();

        first.WhenDrawn = [&] {
            first.Add<Mark>();
            hidden.IsShown = true;
            removed.Remove();
        };
        CHECK(DrawScreen(screen).size() == 1);

        first.WhenDrawn = nullptr;
        CHECK(DrawScreen(screen).size() == 3);
    }

    TEST_CASE("A screen that is hidden or has no layout yet draws nothing, and its Opacity counts for all") {
        Screen screen;
        screen.Add<Mark>();
        screen.Draw(1.0f);
        CHECK(s_Drawn.empty());

        screen.Opacity = 0.5f;
        CHECK(DrawScreen(screen).at(0).Opacity == 0.5f);

        screen.IsShown = false;
        CHECK(DrawScreen(screen).empty());
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, a back is faded and has a frame around it, and lines lie under later widgets") {
        if (!DrawnPicture::CanDraw())
            return;

        struct Cross : Widget {
            void OnDraw(const AABB2D& box) override {
                Renderer2D::DrawQuad((box.Min + box.Max) * 0.5f, { box.GetSize().X, box.GetSize().Y, 1.0f }, Vec3f(), Vec4f(0.0f, 0.0f, 1.0f, 1.0f));
                const float middle = (box.Min.Y + box.Max.Y) * 0.5f;
                Renderer2D::DrawLine({ box.Min.X, middle, 0.0f }, { box.Max.X, middle, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            }
        };

        Screen screen;
        Cross& cross = screen.Add<Cross>();
        cross.Width = 20.0f;
        cross.Height = 11.0f;
        cross.Padding = 2.0f;
        cross.Back.Color = Vec4f(1.0f, 0.0f, 0.0f, 1.0f);
        cross.Opacity = 0.5f;

        Widget& cover = screen.Add<Widget>();
        cover.Width = 10.0f;
        cover.Height = 11.0f;
        cover.Back.Color = Vec4f(0.0f, 1.0f, 0.0f, 1.0f);

        screen.Update(0.0f);
        screen.LayOut({ 40.0f, 20.0f });
        DrawnPicture picture(40, 20, [&] { screen.Draw(1.0f); });

        CHECK(picture.GetColor(30, 10) == Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
        CHECK(picture.GetColor(19, 14).X == doctest::Approx(0.5f).epsilon(0.01));
        CHECK(picture.GetColor(19, 14).Z == 0.0f);
        CHECK(picture.GetColor(15, 11).Z == doctest::Approx(0.5f).epsilon(0.01));
        CHECK(picture.GetColor(15, 14).Y > 0.3f);
        CHECK(picture.GetColor(5, 14) == Vec4f(0.0f, 1.0f, 0.0f, 1.0f));
    }
#endif
}
