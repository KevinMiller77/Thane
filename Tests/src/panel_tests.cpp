#include <doctest/doctest.h>

#include <limits>
#include <vector>

#include "warning_log.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec2f s_Window = { 1000.0f, 500.0f };

    constexpr float s_Endless = std::numeric_limits<float>::infinity();

    struct Endless : Widget {
    protected:
        Vec2f GetContentSize(const Vec2f&) const override { return MeasureChild(*GetShownChildren().front(), Vec2f(s_Endless)); }
    };

    struct Asked : Widget {
        bool MeasuredIn(const Vec2f& room) const { return std::find(Rooms.begin(), Rooms.end(), room) != Rooms.end(); }

        mutable std::vector<Vec2f> Rooms;

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override {
            Rooms.push_back(room);
            return { 30.0f, 40.0f };
        }
    };
}

TEST_SUITE("Panel") {
    TEST_CASE("Each of the nine places, with the bottom left as zero") {
        const std::pair<Place, Vec2f> places[] = {
            { Place::TopLeft,    { 0.0f, 400.0f } }, { Place::Top,    { 400.0f, 400.0f } }, { Place::TopRight,    { 800.0f, 400.0f } },
            { Place::Left,       { 0.0f, 200.0f } }, { Place::Center, { 400.0f, 200.0f } }, { Place::Right,       { 800.0f, 200.0f } },
            { Place::BottomLeft, { 0.0f, 0.0f } },   { Place::Bottom, { 400.0f, 0.0f } },   { Place::BottomRight, { 800.0f, 0.0f } }
        };

        for (const auto& [place, corner] : places) {
            Screen screen;
            Block& block = screen.Add<Block>(Vec2f(200.0f, 100.0f));
            block.Place = place;
            screen.LayOut(s_Window);
            CheckBox(block, corner.X, corner.Y, 200.0f, 100.0f);
        }
    }

    TEST_CASE("Offset moves a widget with all that is in it, and nobody else") {
        Screen screen;
        Panel& moved = screen.Add<Panel>();
        Block& inside = moved.Add<Block>(Vec2f(50.0f, 50.0f));
        Block& other = screen.Add<Block>(Vec2f(50.0f, 50.0f));

        moved.Offset = { 10.0f, -20.0f };
        screen.LayOut(s_Window);
        CheckBox(moved, 10.0f, 430.0f, 50.0f, 50.0f);
        CheckBox(inside, 10.0f, 430.0f, 50.0f, 50.0f);
        CheckBox(other, 0.0f, 450.0f, 50.0f, 50.0f);
    }

    TEST_CASE("The three sizes in a panel with a size of its own") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Width = 400.0f;
        panel.Height = Size::Fill();
        panel.Padding = { 20.0f, 10.0f };

        Block& content = panel.Add<Block>(Vec2f(30.0f, 40.0f));
        Block& number = panel.Add<Block>(Vec2f(30.0f, 40.0f));
        number.Width = 100.0f;
        number.Height = 200.0f;
        Block& fill = panel.Add<Block>(Vec2f(30.0f, 40.0f));
        fill.Width = Size::Fill();
        fill.Height = Size::Fill(2.0f);

        screen.LayOut(s_Window);
        CheckBox(panel, 0.0f, 0.0f, 400.0f, 500.0f);
        CheckBox(content, 20.0f, 450.0f, 30.0f, 40.0f);
        CheckBox(number, 20.0f, 290.0f, 100.0f, 200.0f);
        CheckBox(fill, 20.0f, 10.0f, 360.0f, 480.0f);

        number.Width = -5.0f;
        screen.LayOut(s_Window);
        CheckBox(number, 20.0f, 290.0f, 0.0f, 200.0f);
    }

    TEST_CASE("A panel is as big as its largest children and its padding") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Padding = { 20.0f, 10.0f };
        panel.Add<Block>(Vec2f(100.0f, 40.0f));
        panel.Add<Block>(Vec2f(30.0f, 60.0f)).Offset = { 500.0f, 0.0f };

        Panel& empty = screen.Add<Panel>();
        empty.Padding = 8.0f;

        screen.LayOut(s_Window);
        CheckBox(panel, 0.0f, 420.0f, 140.0f, 80.0f);
        CheckBox(empty, 0.0f, 484.0f, 16.0f, 16.0f);
    }

    TEST_CASE("Every widget can have padding, and its content only gets the room inside") {
        Screen screen;
        Block& block = screen.Add<Block>(Vec2f(30.0f, 40.0f));
        block.Padding = { 5.0f, 10.0f };
        Wrapped& narrow = screen.Add<Wrapped>();
        narrow.Width = 80.0f;
        narrow.Padding = 10.0f;

        screen.LayOut(s_Window);
        CheckBox(block, 0.0f, 440.0f, 40.0f, 60.0f);
        CheckBox(narrow, 0.0f, 460.0f, 80.0f, 40.0f);
    }

    TEST_CASE("A room without an end has none inside the padding either") {
        Screen screen;
        Endless& endless = screen.Add<Endless>();
        Asked& inside = endless.Add<Asked>();
        for (const Vec2f& padding : { Vec2f(), Vec2f(5.0f, 10.0f) }) {
            inside.Padding = padding;
            screen.LayOut(s_Window);
            CHECK(endless.GetBox().GetSize() == Vec2f(30.0f, 40.0f) + padding * 2.0f);
        }

        CHECK(inside.MeasuredIn(Vec2f(s_Endless)));
    }

    TEST_CASE("The height comes from the width it gets") {
        Screen screen;
        Wrapped& wide = screen.Add<Wrapped>();
        Wrapped& narrow = screen.Add<Wrapped>();
        narrow.Width = 60.0f;
        Panel& panel = screen.Add<Panel>();
        panel.MaxWidth = 50.0f;
        panel.Padding = 10.0f;
        Wrapped& inside = panel.Add<Wrapped>();

        screen.LayOut(s_Window);
        CheckBox(wide, 0.0f, 490.0f, 120.0f, 10.0f);
        CheckBox(narrow, 0.0f, 480.0f, 60.0f, 20.0f);
        CheckBox(inside, 10.0f, 450.0f, 30.0f, 40.0f);
    }

    TEST_CASE("The smallest and largest size count for each kind of size, and the smallest wins") {
        for (Size size : { Size::Content(), Size(300.0f), Size::Fill() }) {
            Screen screen;
            Block& block = screen.Add<Block>(Vec2f(300.0f, 300.0f));
            block.Width = size;
            block.Height = size;

            block.MaxWidth = 200.0f;
            block.MaxHeight = 150.0f;
            screen.LayOut(s_Window);
            CheckBox(block, 0.0f, 350.0f, 200.0f, 150.0f);

            block.MinWidth = 250.0f;
            block.MinHeight = 600.0f;
            screen.LayOut(s_Window);
            CheckBox(block, 0.0f, -100.0f, 250.0f, 600.0f);
        }
    }

    TEST_CASE("A child that is bigger than its parent sticks out on the sides away from its place") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Width = 100.0f;
        panel.Height = 100.0f;
        panel.Place = Place::BottomLeft;

        Block& corner = panel.Add<Block>(Vec2f(300.0f, 100.0f));
        Block& center = panel.Add<Block>(Vec2f(300.0f, 100.0f));
        center.Place = Place::Center;

        screen.LayOut(s_Window);
        CheckBox(panel, 0.0f, 0.0f, 100.0f, 100.0f);
        CheckBox(corner, 0.0f, 0.0f, 300.0f, 100.0f);
        CheckBox(center, -100.0f, 0.0f, 300.0f, 100.0f);
    }

    TEST_CASE("Fill in a parent as big as its content is as big as its own, and a warning says what to do") {
        Screen screen;
        Panel& menu = screen.Add<Panel>();
        menu.SetName("Menu");
        menu.Height = 100.0f;
        Panel& inner = menu.Add<Panel>();
        inner.SetName("Inner");
        inner.Width = Size::Fill();
        inner.Height = Size::Fill();
        Block& deep = inner.Add<Block>(Vec2f(30.0f, 40.0f));
        deep.Width = Size::Fill();

        WarningLog log;
        screen.LayOut(s_Window);
        screen.LayOut(s_Window);
        CheckBox(inner, 0.0f, 400.0f, 30.0f, 100.0f);
        CheckBox(deep, 0.0f, 460.0f, 30.0f, 40.0f);

        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Inner wants all the room that is left, but Menu has no Width of its own. Give it a number or Fill") != std::string::npos);

        menu.Width = 200.0f;
        screen.LayOut(s_Window);
        CheckBox(deep, 0.0f, 460.0f, 200.0f, 40.0f);
        CHECK(log.Warnings.size() == 1);
    }

    TEST_CASE("Each side has a warning of its own") {
        Screen screen;
        Panel& menu = screen.Add<Panel>();
        menu.Width = 100.0f;
        Block& block = menu.Add<Block>(Vec2f(30.0f, 40.0f));
        block.Width = Size::Fill();
        block.Height = Size::Fill();

        WarningLog log;
        screen.LayOut(s_Window);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("has no Height of its own") != std::string::npos);

        menu.Width = Size::Content();
        menu.Height = 100.0f;
        screen.LayOut(s_Window);
        REQUIRE(log.Warnings.size() == 2);
        CHECK(log.Warnings[1].find("has no Width of its own") != std::string::npos);
    }

    TEST_CASE("Fill uses the room that the smallest size of its parent gives") {
        Screen screen;
        Panel& menu = screen.Add<Panel>();
        menu.MinWidth = 200.0f;
        menu.MinHeight = 100.0f;
        menu.Padding = 10.0f;
        Panel& inner = menu.Add<Panel>();
        inner.Width = Size::Fill();
        inner.Height = Size::Fill();
        Block& deep = inner.Add<Block>(Vec2f(30.0f, 40.0f));
        deep.Width = Size::Fill();

        WarningLog log;
        screen.LayOut(s_Window);
        CheckBox(menu, 0.0f, 400.0f, 200.0f, 100.0f);
        CheckBox(inner, 10.0f, 410.0f, 180.0f, 80.0f);
        CheckBox(deep, 10.0f, 450.0f, 180.0f, 40.0f);

        deep.Content.X = 300.0f;
        screen.LayOut(s_Window);
        CheckBox(menu, 0.0f, 400.0f, 320.0f, 100.0f);
        CheckBox(deep, 10.0f, 450.0f, 300.0f, 40.0f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("A hidden widget takes no room") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Add<Block>(Vec2f(100.0f, 100.0f)).IsShown = false;
        panel.Add<Block>(Vec2f(20.0f, 20.0f));

        screen.LayOut(s_Window);
        CheckBox(panel, 0.0f, 480.0f, 20.0f, 20.0f);
    }

    TEST_CASE("A new size of the window counts at the next layout, and Offset moves the whole screen") {
        Screen screen;
        screen.Padding = 10.0f;
        Block& block = screen.Add<Block>(Vec2f(20.0f, 20.0f));
        block.Place = Place::TopRight;

        screen.LayOut(s_Window);
        CheckBox(block, 970.0f, 470.0f, 20.0f, 20.0f);

        screen.Offset = { 0.0f, 50.0f };
        screen.LayOut({ 200.0f, 100.0f });
        CheckBox(screen, 0.0f, 50.0f, 200.0f, 100.0f);
        CheckBox(block, 170.0f, 120.0f, 20.0f, 20.0f);
    }
}
