#include <doctest/doctest.h>

#include <Thane.h>

#include "clicked_page.h"
#include "drawn_picture.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    struct ScrollPage : ClickedPage {
        explicit ScrollPage(ScrollDirection direction = ScrollDirection::Vertical) {
            Look bar, knob;
            bar.Padding = Vec2f();
            bar.Size = { 10.0f, 10.0f };
            knob.Size = { 20.0f, 20.0f };
            Window.Style = CreateRef<UIStyle>();
            Window.Style.Get()->SetLook("ScrollBar", bar);
            Window.Style.Get()->SetLook("ScrollKnob", knob);
            Area.ShowsBar = false;
            Area.Direction = direction;
            Area.Width = Area.Height = 100.0f;
        }

        Button& AddButton(Widget& parent, float width, float height) {
            Button& button = parent.Add<Button>();
            button.Width = width;
            button.Height = height;

            return button;
        }

        bool ScrollBy(float right, float down) {
            const bool hasMoved = Area.ScrollBy({ right, down });
            RunFrame();

            return hasMoved;
        }

        Scroll& Area = Window.Add<Scroll>();
    };
}

TEST_SUITE("Scroll") {
    TEST_CASE("Its child begins at the top, moves up when it scrolls down, and stops at both ends") {
        ScrollPage page;
        Block& inside = page.Area.Add<Block>(Vec2f(80.0f, 250.0f));
        page.RunFrame();
        CheckBox(page.Area, 0.0f, 400.0f, 100.0f, 100.0f);
        CheckBox(inside, 0.0f, 250.0f, 80.0f, 250.0f);

        CHECK(page.ScrollBy(0.0f, 40.0f));
        CheckBox(inside, 0.0f, 290.0f, 80.0f, 250.0f);
        CHECK(page.ScrollBy(0.0f, 500.0f));
        CheckBox(inside, 0.0f, 400.0f, 80.0f, 250.0f);
        CHECK_FALSE(page.ScrollBy(0.0f, 1.0f));
        CHECK_FALSE(page.ScrollBy(10.0f, 0.0f));

        inside.Content.Y = 120.0f;
        page.RunFrame();
        CheckBox(inside, 0.0f, 400.0f, 80.0f, 120.0f);
        CHECK(page.ScrollBy(0.0f, -500.0f));
        CHECK_FALSE(page.ScrollBy(0.0f, -1.0f));
    }

    TEST_CASE("To the right, and both ways") {
        ScrollPage page(ScrollDirection::Horizontal);
        Block& inside = page.Area.Add<Block>(Vec2f(250.0f, 300.0f));
        page.RunFrame();
        CHECK(page.ScrollBy(30.0f, 30.0f));
        CheckBox(inside, -30.0f, 200.0f, 250.0f, 300.0f);

        page.Area.Direction = ScrollDirection::Both;
        page.RunFrame();
        CHECK(page.ScrollBy(0.0f, 30.0f));
        CheckBox(inside, -30.0f, 230.0f, 250.0f, 300.0f);
    }

    TEST_CASE("Without a size of its own it is as big as its child, but never bigger than the room") {
        ScrollPage page;
        page.Area.Height = Thane::Size::Content();
        page.Area.Width = Thane::Size::Content();
        Block& inside = page.Area.Add<Block>(Vec2f(80.0f, 250.0f));
        page.RunFrame();
        CheckBox(page.Area, 0.0f, 250.0f, 80.0f, 250.0f);
        CHECK_FALSE(page.ScrollBy(0.0f, 1.0f));

        inside.Content.Y = 2000.0f;
        page.RunFrame();
        CheckBox(page.Area, 0.0f, 0.0f, 80.0f, 500.0f);
        CHECK(page.ScrollBy(0.0f, 1.0f));
    }

    TEST_CASE("What is in it has room without an end that way, and words still break at the side") {
        ScrollPage page;
        Column& column = page.Area.Add<Column>();
        column.Width = Thane::Size::Fill();
        const Label& label = column.Add<Label>("Many words that need more than one line, and then even more of them");
        const Block& last = column.Add<Block>(Vec2f(10.0f, 300.0f));
        page.RunFrame();
        CHECK(column.GetBox().GetSize().X == 100.0f);
        CHECK(label.GetBox().GetSize().X <= 100.0f);
        CHECK(label.GetBox().GetSize().Y > 100.0f);
        CHECK(last.GetBox().GetSize().Y == 300.0f);
        CHECK(column.GetBox().GetSize().Y == doctest::Approx(label.GetBox().GetSize().Y + 300.0f));
    }

    TEST_CASE("Sideways, words stay on one line and a grid takes all columns that it is told to fit") {
        ScrollPage page(ScrollDirection::Horizontal);
        Row& row = page.Area.Add<Row>();
        const Label& label = row.Add<Label>("Many words that would need more than one line in a box as narrow as this");
        Grid& grid = row.Add<Grid>();
        grid.CellWidth = 60.0f;
        for (int i = 0; i < 4; i++)
            grid.Add<Block>(Vec2f(10.0f, 20.0f));
        page.RunFrame();
        CHECK(label.GetBox().GetSize().X > 300.0f);
        CHECK(grid.GetBox().GetSize() == Vec2f(240.0f, 20.0f));
    }

    TEST_CASE("A child that fills is as high as what is seen, and higher when it needs to be") {
        ScrollPage page;
        Column& column = page.Area.Add<Column>();
        column.Height = Thane::Size::Fill();
        Block& block = column.Add<Block>(Vec2f(10.0f, 30.0f));
        page.RunFrame();
        CHECK(column.GetBox().GetSize().Y == 100.0f);
        block.Content.Y = 170.0f;
        page.RunFrame();
        CHECK(column.GetBox().GetSize().Y == 170.0f);
    }

    TEST_CASE("Its bar is only there when something doesn't fit, takes room, and shows which part is seen") {
        ScrollPage page;
        page.Area.ShowsBar = true;
        Panel& inside = page.Area.Add<Panel>();
        inside.Width = Thane::Size::Fill();
        inside.Height = 100.0f;
        page.RunFrame();
        CHECK(inside.GetBox().GetSize().X == 100.0f);

        inside.Height = 400.0f;
        page.RunFrame();
        CHECK(inside.GetBox().GetSize().X == 90.0f);
        CheckBox(page.Window.Get<Widget>("ScrollBar1"), 90.0f, 400.0f, 10.0f, 100.0f);
        const Widget& knob = page.Window.Get<Widget>("ScrollKnob1");
        CheckBox(knob, 90.0f, 475.0f, 10.0f, 25.0f);
        page.ScrollBy(0.0f, 150.0f);
        CheckBox(knob, 90.0f, 437.5f, 10.0f, 25.0f);

        inside.Height = 10000.0f;
        page.RunFrame();
        CHECK(knob.GetBox().GetSize().Y == 20.0f);
        page.ScrollBy(0.0f, 10000.0f);
        CHECK(knob.GetBox().Min.Y == doctest::Approx(400.0f));
    }

    TEST_CASE("What rounding leaves over is nothing to scroll to") {
        ScrollPage page;
        Block& inside = page.Area.Add<Block>(Vec2f(80.0f, 100.005f));
        page.RunFrame();
        CHECK(page.Area.GetSeenPart(1).Length == 1.0f);
        CHECK_FALSE(page.ScrollBy(0.0f, 1.0f));

        inside.Content.Y = 250.0f;
        page.RunFrame();
        CHECK(page.ScrollBy(0.0f, 149.995f));
        CHECK_FALSE(page.ScrollBy(0.0f, 1.0f));
    }

    TEST_CASE("Both ways, one bar can make the other one necessary") {
        ScrollPage page(ScrollDirection::Both);
        page.Area.ShowsBar = true;
        Block& inside = page.Area.Add<Block>(Vec2f(95.0f, 100.0f));
        page.RunFrame();
        CHECK_FALSE(page.ScrollBy(100.0f, 100.0f));

        inside.Content.Y = 101.0f;
        page.RunFrame();
        CHECK(page.ScrollBy(100.0f, 100.0f));
        CheckBox(inside, -5.0f, 410.0f, 95.0f, 101.0f);
        CheckBox(page.Window.Get<Widget>("ScrollBar"), 0.0f, 400.0f, 90.0f, 10.0f);
    }

    TEST_CASE("The knob is dragged from where it was grabbed, and a press beside it brings it there") {
        ScrollPage page;
        page.Area.ShowsBar = true;
        const Block& inside = page.Area.Add<Block>(Vec2f(10.0f, 400.0f));
        page.RunFrame();
        const auto drag = [&](float y) {
            page.PointAt(Vec2f(95.0f, y));
            page.RunFrame();
            return inside.GetBox().Max.Y - 500.0f;
        };
        drag(480.0f);
        page.Press();
        CHECK(drag(480.0f) == 0.0f);
        CHECK(drag(465.0f) == doctest::Approx(60.0f));
        CHECK(drag(-50.0f) == doctest::Approx(300.0f));
        page.Release();
        CHECK(drag(480.0f) == doctest::Approx(300.0f));

        page.Press();
        page.RunFrame();
        CHECK(drag(480.0f) == doctest::Approx(30.0f));
        page.Release();
    }

    TEST_CASE("A game that clears it and fills it again still has a bar, and nothing can have the focus but what it put there") {
        ScrollPage page;
        page.Area.ShowsBar = true;
        page.Area.Add<Block>(Vec2f(10.0f, 400.0f));
        page.RunFrame();
        page.Area.Clear();
        page.Area.Add<Block>(Vec2f(10.0f, 400.0f));
        page.RunFrame();
        page.RunFrame();
        CHECK(page.Window.Get<Widget>("ScrollBar1").GetBox().GetSize() == Vec2f(10.0f, 100.0f));
        page.Window.GetFocus().Refresh();
        CHECK(page.Window.GetFocus().Get() == nullptr);
    }

    TEST_CASE("What sticks out of it can't be pressed") {
        ScrollPage page;
        Column& column = page.Area.Add<Column>();
        Button& first = page.AddButton(column, 80.0f, 80.0f);
        Button& second = page.AddButton(column, 80.0f, 80.0f);
        int clicks = 0;
        first.OnClick = second.OnClick = [&] { clicks++; };
        page.RunFrame();
        page.Click(Vec2f(40.0f, 410.0f));
        CHECK(clicks == 1);
        page.Click(Vec2f(40.0f, 390.0f));
        CHECK(clicks == 1);

        page.ScrollBy(0.0f, 60.0f);
        page.Click(Vec2f(40.0f, 410.0f));
        CHECK(clicks == 2);
        page.Click(Vec2f(40.0f, 510.0f));
        CHECK(clicks == 2);
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, it cuts what sticks out, inside its padding, and one inside another at both") {
        if (!DrawnPicture::CanDraw())
            return;

        const Vec4f red = { 1.0f, 0.0f, 0.0f, 1.0f }, blue = { 0.0f, 0.0f, 1.0f, 1.0f }, green = { 0.0f, 1.0f, 0.0f, 1.0f };
        DrawnPicture picture(10, 10, [&] {
            Screen screen;
            Scroll& outer = screen.Add<Scroll>();
            outer.Width = outer.Height = 8.0f;
            outer.Padding = Vec2f(1.0f, 1.0f);
            outer.Back.Color = blue;
            Scroll& inner = outer.Add<Scroll>();
            outer.ShowsBar = inner.ShowsBar = false;
            inner.Height = 20.0f;
            inner.Width = 3.0f;
            Panel& inside = inner.Add<Panel>();
            inside.Back.Color = red;
            inside.Width = 20.0f;
            inside.Height = 20.0f;
            Panel& after = screen.Add<Panel>();
            after.Place = Place::BottomRight;
            after.Width = after.Height = 2.0f;
            after.Back.Color = green;

            screen.Update(0.0f);
            screen.LayOut({ 10.0f, 10.0f });
            screen.Draw(1.0f);
        });
        CHECK(picture.GetColor(0, 5) == blue);
        CHECK(picture.GetColor(2, 5) == red);
        CHECK(picture.GetColor(5, 5) == blue);
        CHECK(picture.GetColor(7, 5) == blue);
        CHECK(picture.GetColor(8, 5) == Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
        CHECK(picture.GetColor(9, 0) == green);
    }
#endif
}
