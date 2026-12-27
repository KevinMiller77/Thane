#include <doctest/doctest.h>

#include <limits>
#include <utility>
#include <vector>

#include <Thane.h>

#include "drawn_picture.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const AABB2D s_Box = { { 10.0f, 20.0f }, { 110.0f, 60.0f } };

    struct Meter : Bar {
        using Bar::Bar;
        using Bar::FindFilledPart;
        using Widget::GetLook;
    };

    void CheckArea(const Meter& meter, const AABB2D& expected) {
        const AABB2D area = meter.FindFilledPart(s_Box);
        CHECK(area.Min == expected.Min);
        CHECK(area.Max == expected.Max);
    }

    Ref<Sprite> MakeFourColors() {
        Ref<TextureAsset> texture = CreateRef<TextureAsset>();
        texture->SetFile({
            0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 1, 0, 32, 0x28,
            0, 0, 255, 255,   0, 255, 0, 255,   255, 0, 0, 255,   255, 255, 255, 255
        });

        return Sprite::Create(texture);
    }

    void RunFrame(Screen& screen) {
        screen.Update(0.0f);
        screen.LayOut({ 1000.0f, 500.0f });
    }
}

TEST_SUITE("Bar") {
    TEST_CASE("It fills from any side") {
        Meter meter(0.25f);
        CheckArea(meter, { { 10.0f, 20.0f }, { 35.0f, 60.0f } });

        meter.Start = BarStart::Right;
        CheckArea(meter, { { 85.0f, 20.0f }, { 110.0f, 60.0f } });

        meter.Start = BarStart::Bottom;
        CheckArea(meter, { { 10.0f, 20.0f }, { 110.0f, 30.0f } });

        meter.Start = BarStart::Top;
        CheckArea(meter, { { 10.0f, 50.0f }, { 110.0f, 60.0f } });
    }

    TEST_CASE("A number outside 0 to 1 is full or empty, and none at all is empty") {
        const float infinite = std::numeric_limits<float>::infinity();
        const std::pair<float, float> widths[] = {
            { 0.0f, 0.0f }, { 1.0f, 100.0f }, { -3.0f, 0.0f }, { 7.0f, 100.0f },
            { infinite, 100.0f }, { -infinite, 0.0f }, { std::numeric_limits<float>::quiet_NaN(), 0.0f }
        };

        for (const auto& [value, width] : widths)
            CHECK(Meter(value).FindFilledPart(s_Box).GetSize().X == width);
    }

    TEST_CASE("It has the size of its look, and its own wins") {
        Screen screen;
        Meter& meter = screen.Add<Meter>();
        RunFrame(screen);
        const Vec2f usual = meter.GetBox().GetSize();
        CHECK(usual.X > usual.Y);
        CHECK(usual.Y > 0.0f);

        Look wide;
        wide.Size = { 300.0f, 10.0f };
        wide.Padding = Vec2f();
        screen.Style = CreateRef<UIStyle>();
        screen.Style.Get()->SetLook("Bar", wide);
        RunFrame(screen);
        CheckBox(meter, 0.0f, 490.0f, 300.0f, 10.0f);

        meter.Width = 50.0f;
        RunFrame(screen);
        CheckBox(meter, 0.0f, 490.0f, 50.0f, 10.0f);
    }

    TEST_CASE("Its value and the color it is filled with can be functions") {
        float fuel = 0.5f;
        Screen screen;
        Meter& meter = screen.Add<Meter>([&] { return fuel; });
        meter.Fill.Color = [&] { return Vec4f(1.0f - fuel, fuel, 0.0f, 1.0f); };
        RunFrame(screen);
        CHECK(meter.FindFilledPart(s_Box).GetSize().X == 50.0f);

        fuel = 0.25f;
        RunFrame(screen);
        CHECK(meter.FindFilledPart(s_Box).GetSize().X == 25.0f);
        CHECK(meter.Fill.GetOver(meter.GetLook().Fill).Color == Vec4f(0.75f, 0.25f, 0.0f, 1.0f));
    }

    TEST_CASE("A little above 0 is one pixel at the side it starts from, and 0 is none") {
        const std::pair<BarStart, AABB2D> sides[] = {
            { BarStart::Left,   { { 10.0f, 20.0f }, { 11.0f, 60.0f } } },
            { BarStart::Right,  { { 109.0f, 20.0f }, { 110.0f, 60.0f } } },
            { BarStart::Bottom, { { 10.0f, 20.0f }, { 110.0f, 21.0f } } },
            { BarStart::Top,    { { 10.0f, 59.0f }, { 110.0f, 60.0f } } }
        };

        for (const auto& [start, expected] : sides) {
            Meter meter(0.0001f);
            meter.Start = start;
            CheckArea(meter, expected);

            meter.Value = 0.0f;
            const Vec2f empty = meter.FindFilledPart(s_Box).GetSize();
            CHECK(empty.X * empty.Y == 0.0f);
        }
    }

    TEST_CASE("The Size of a look is the smallest content of any widget, and its padding comes on top") {
        Look wide;
        wide.Size = { 80.0f, 10.0f };
        wide.Padding = Vec2f(5.0f, 2.0f);

        Screen screen;
        screen.Style = CreateRef<UIStyle>();
        screen.Style.Get()->SetLook("Block", wide);
        Block& block = screen.Add<Block>(Vec2f(20.0f, 30.0f));
        RunFrame(screen);
        CheckBox(block, 0.0f, 466.0f, 90.0f, 34.0f);

        block.Content = { 100.0f, 5.0f };
        RunFrame(screen);
        CheckBox(block, 0.0f, 486.0f, 110.0f, 14.0f);
    }

    TEST_CASE("The color of the engine's look doesn't tint the pictures of a game") {
        Look framed;
        framed.Back.Sprite = CreateRef<Sprite>();
        framed.Fill.Sprite = CreateRef<Sprite>();

        Screen screen;
        screen.Style = CreateRef<UIStyle>();
        screen.Style.Get()->SetLook("Bar", framed);
        Meter& styled = screen.Add<Meter>(0.5f);
        Meter& own = screen.Add<Meter>(0.5f);
        own.Back.Sprite = CreateRef<Sprite>();
        own.Fill.Sprite = CreateRef<Sprite>();
        RunFrame(screen);

        for (const Meter* meter : { &styled, &own }) {
            CHECK_FALSE(meter->Back.GetOver(meter->GetLook().Back).Color);
            CHECK_FALSE(meter->Fill.GetOver(meter->GetLook().Fill).Color);
        }
    }

    TEST_CASE("A bar that is off is paler in the engine's look") {
        Screen screen;
        Meter& meter = screen.Add<Meter>(0.5f);
        RunFrame(screen);
        const Vec4f on = meter.GetLook().Fill.Color.value();

        meter.IsEnabled = false;
        RunFrame(screen);
        CHECK(meter.GetLook().Fill.Color.value().W < on.W);
        CHECK(meter.GetLook().Back.Color);
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, CropsEmptySpace shows a part of its picture, and without it the whole one is shorter") {
        if (!DrawnPicture::CanDraw())
            return;

        const Vec4f red = { 1.0f, 0.0f, 0.0f, 1.0f }, green = { 0.0f, 1.0f, 0.0f, 1.0f };
        const Vec4f blue = { 0.0f, 0.0f, 1.0f, 1.0f }, white = { 1.0f, 1.0f, 1.0f, 1.0f }, black = { 0.0f, 0.0f, 0.0f, 1.0f };
        const std::pair<bool, std::vector<Vec4f>> expected[] = {
            { true,  { red, red, green, green, black, black, black, black } },
            { false, { red, green, blue, white, black, black, black, black } }
        };

        for (const auto& [cuts, colors] : expected) {
            CAPTURE(cuts);
            DrawnPicture picture(8, 4, [&] {
                Screen screen;
                Bar& bar = screen.Add<Bar>(0.5f);
                bar.Width = 8.0f;
                bar.Height = 4.0f;
                bar.Padding = Vec2f();
                bar.Fill.Sprite = MakeFourColors();
                bar.CropsEmptySpace = cuts;

                screen.Update(0.0f);
                screen.LayOut({ 8.0f, 4.0f });
                screen.Draw(1.0f);
            });

            for (int x = 0; x < 8; x++) {
                CAPTURE(x);
                CHECK(picture.GetColor(x, 2) == colors[x]);
            }
        }
    }
#endif
}
