#include <doctest/doctest.h>

#include "warning_log.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec2f s_Window = { 1000.0f, 500.0f };

    Block& AddFilling(Widget& parent, float shares = 1.0f) {
        Block& block = parent.Add<Block>(Vec2f(10.0f, 10.0f));
        block.Width = Size::Fill(shares);
        return block;
    }

    float GetWidth(const Widget& widget) { return widget.GetBox().Max.X - widget.GetBox().Min.X; }

    struct WideRow {
        Screen Window;
        Row& Line = Window.Add<Row>();

        WideRow() { Line.Width = 1000.0f; }
        void LayOut() { Window.LayOut(s_Window); }
    };
}

TEST_SUITE("Row and Column") {
    TEST_CASE("A row goes from left to right, and a column from the top down") {
        Screen screen;
        Row& row = screen.Add<Row>();
        row.Gap = 5.0f;
        row.Padding = { 10.0f, 20.0f };
        Block& left = row.Add<Block>(Vec2f(30.0f, 40.0f));
        Block& right = row.Add<Block>(Vec2f(50.0f, 60.0f));

        Column& column = screen.Add<Column>();
        column.Gap = 5.0f;
        column.Padding = { 10.0f, 20.0f };
        Block& top = column.Add<Block>(Vec2f(30.0f, 40.0f));
        Block& bottom = column.Add<Block>(Vec2f(50.0f, 60.0f));

        screen.LayOut(s_Window);
        CheckBox(row, 0.0f, 400.0f, 105.0f, 100.0f);
        CheckBox(left, 10.0f, 440.0f, 30.0f, 40.0f);
        CheckBox(right, 45.0f, 420.0f, 50.0f, 60.0f);
        CheckBox(column, 0.0f, 355.0f, 70.0f, 145.0f);
        CheckBox(top, 10.0f, 440.0f, 30.0f, 40.0f);
        CheckBox(bottom, 10.0f, 375.0f, 50.0f, 60.0f);
    }

    TEST_CASE("Place is ignored, and Offset moves nobody else") {
        WideRow row;
        Block& first = row.Line.Add<Block>(Vec2f(30.0f, 40.0f));
        first.Place = Place::BottomRight;
        first.Offset = { 7.0f, 0.0f };
        Block& second = row.Line.Add<Block>(Vec2f(30.0f, 40.0f));

        row.LayOut();
        CheckBox(first, 7.0f, 460.0f, 30.0f, 40.0f);
        CheckBox(second, 30.0f, 460.0f, 30.0f, 40.0f);
    }

    TEST_CASE("Align is for the other direction") {
        for (Align align : { Align::Start, Align::Center, Align::End }) {
            Screen screen;
            Row& row = screen.Add<Row>();
            row.Align = align;
            row.Height = 100.0f;
            Block& inRow = row.Add<Block>(Vec2f(20.0f, 20.0f));

            Column& column = screen.Add<Column>();
            column.Align = align;
            column.Width = 100.0f;
            Block& inColumn = column.Add<Block>(Vec2f(20.0f, 20.0f));

            screen.LayOut(s_Window);
            CheckBox(inRow, 0.0f, 480.0f - 40.0f * (float)align, 20.0f, 20.0f);
            CheckBox(inColumn, 40.0f * (float)align, 480.0f, 20.0f, 20.0f);
        }
    }

    TEST_CASE("Spread says where the room goes that is left over") {
        const std::pair<Spread, Vec2f> spreads[] = {
            { Spread::Start,   { 0.0f, 110.0f } },
            { Spread::Center,  { 395.0f, 505.0f } },
            { Spread::End,     { 790.0f, 900.0f } },
            { Spread::Between, { 0.0f, 900.0f } },
            { Spread::Evenly,  { 790.0f / 3.0f, 110.0f + 790.0f * 2.0f / 3.0f } }
        };

        for (const auto& [spread, lefts] : spreads) {
            WideRow row;
            row.Line.Gap = 10.0f;
            row.Line.Spread = spread;
            Block& first = row.Line.Add<Block>(Vec2f(100.0f, 10.0f));
            Block& second = row.Line.Add<Block>(Vec2f(100.0f, 10.0f));

            row.LayOut();
            CHECK(first.GetBox().Min.X == doctest::Approx(lefts.X));
            CHECK(second.GetBox().Min.X == doctest::Approx(lefts.Y));

            second.Remove();
            row.LayOut();
            CHECK((spread != Spread::Between || first.GetBox().Min.X == 0.0f));
        }
    }

    TEST_CASE("In a column, End is at the bottom") {
        Screen screen;
        Column& column = screen.Add<Column>();
        column.Height = Size::Fill();
        column.Spread = Spread::End;
        Block& first = column.Add<Block>(Vec2f(10.0f, 100.0f));
        Block& second = column.Add<Block>(Vec2f(10.0f, 50.0f));

        screen.LayOut(s_Window);
        CheckBox(first, 0.0f, 50.0f, 10.0f, 100.0f);
        CheckBox(second, 0.0f, 0.0f, 10.0f, 50.0f);
    }

    TEST_CASE("With too little room, Center sticks out on both sides and End at the left") {
        for (const auto& [spread, left] : { std::pair(Spread::Center, -300.0f), std::pair(Spread::End, -600.0f) }) {
            WideRow row;
            row.Line.Spread = spread;
            Block& first = row.Line.Add<Block>(Vec2f(800.0f, 10.0f));
            row.Line.Add<Block>(Vec2f(800.0f, 10.0f));

            row.LayOut();
            CheckBox(first, left, 490.0f, 800.0f, 10.0f);
        }
    }

    TEST_CASE("With too little room, Between and Evenly start at the left") {
        for (Spread spread : { Spread::Between, Spread::Evenly }) {
            WideRow row;
            row.Line.Spread = spread;
            row.Line.Add<Block>(Vec2f(800.0f, 10.0f));
            Block& second = row.Line.Add<Block>(Vec2f(800.0f, 10.0f));

            row.LayOut();
            CheckBox(second, 800.0f, 490.0f, 800.0f, 10.0f);
        }
    }

    TEST_CASE("Those that fill share what the others and the gaps leave") {
        WideRow row;
        row.Line.Gap = 10.0f;
        Block& one = AddFilling(row.Line);
        row.Line.Add<Block>(Vec2f(10.0f, 10.0f)).Width = 380.0f;
        Block& two = AddFilling(row.Line, 2.0f);

        row.LayOut();
        CHECK(GetWidth(one) == doctest::Approx(200.0f));
        CHECK(GetWidth(two) == doctest::Approx(400.0f));
        CHECK(two.GetBox().Min.X == doctest::Approx(600.0f));
    }

    TEST_CASE("What one can't use because of its limits goes to the others") {
        WideRow row;
        Block& narrow = AddFilling(row.Line);
        narrow.MaxWidth = 100.0f;
        Block& wide = AddFilling(row.Line);
        wide.MinWidth = 700.0f;
        Block& rest = AddFilling(row.Line);

        row.LayOut();
        CHECK(GetWidth(narrow) == doctest::Approx(100.0f));
        CHECK(GetWidth(wide) == doctest::Approx(700.0f));
        CHECK(GetWidth(rest) == doctest::Approx(200.0f));
    }

    TEST_CASE("In a column, the smallest and largest height count") {
        Screen screen;
        Column& column = screen.Add<Column>();
        column.Height = 500.0f;
        Block& low = column.Add<Block>();
        low.MaxHeight = 100.0f;
        Block& high = column.Add<Block>();
        high.MinHeight = 300.0f;
        Block& rest = column.Add<Block>();
        for (Block* block : { &low, &high, &rest }) {
            block->Width = 10.0f;
            block->Height = Size::Fill();
        }

        screen.LayOut(s_Window);
        CheckBox(low, 0.0f, 400.0f, 10.0f, 100.0f);
        CheckBox(high, 0.0f, 100.0f, 10.0f, 300.0f);
        CheckBox(rest, 0.0f, 0.0f, 10.0f, 100.0f);
    }

    TEST_CASE("The height comes from the width that the ones before leave") {
        WideRow row;
        row.Line.Width = 100.0f;
        row.Line.Add<Block>(Vec2f(40.0f, 10.0f));
        Wrapped& wrapped = row.Line.Add<Wrapped>();

        row.LayOut();
        CheckBox(row.Line, 0.0f, 480.0f, 100.0f, 20.0f);
        CheckBox(wrapped, 40.0f, 480.0f, 60.0f, 20.0f);
    }

    TEST_CASE("The height comes from the width that the smallest width of the row gives") {
        WideRow row;
        row.Line.Width = Size::Content();
        row.Line.MinWidth = 320.0f;
        Wrapped& narrow = row.Line.Add<Wrapped>();
        narrow.Width = Size::Fill();
        Wrapped& wide = row.Line.Add<Wrapped>();
        wide.Width = Size::Fill(3.0f);

        WarningLog log;
        row.LayOut();
        CheckBox(row.Line, 0.0f, 485.0f, 320.0f, 15.0f);
        CheckBox(narrow, 0.0f, 485.0f, 80.0f, 15.0f);
        CheckBox(wide, 80.0f, 490.0f, 240.0f, 10.0f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("The height comes from the width of a child that is wider than the room") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Width = 100.0f;
        Column& column = panel.Add<Column>();
        column.Add<Block>(Vec2f(320.0f, 10.0f));
        Wrapped& wrapped = column.Add<Wrapped>();

        screen.LayOut(s_Window);
        CheckBox(column, 0.0f, 480.0f, 320.0f, 20.0f);
        CheckBox(wrapped, 0.0f, 480.0f, 120.0f, 10.0f);
    }

    TEST_CASE("A child that is wider than the room gives those with Fill no room") {
        Screen screen;
        Panel& panel = screen.Add<Panel>();
        panel.Width = 100.0f;
        Column& column = panel.Add<Column>();
        column.Add<Block>(Vec2f(320.0f, 10.0f));
        Row& row = column.Add<Row>();
        row.Width = Size::Fill();
        row.Add<Wrapped>().Width = Size::Fill();
        row.Add<Wrapped>().Width = Size::Fill(3.0f);

        WarningLog log;
        screen.LayOut(s_Window);
        CheckBox(column, 0.0f, 480.0f, 320.0f, 20.0f);
        CheckBox(row, 0.0f, 480.0f, 240.0f, 10.0f);
        CHECK(log.Warnings.size() == 1);
    }

    TEST_CASE("A smallest width leaves a height of its own alone") {
        WideRow row;
        row.Line.Width = Size::Content();
        row.Line.MinWidth = 200.0f;
        row.Line.Height = 50.0f;
        row.Line.Add<Block>(Vec2f(20.0f, 10.0f));

        row.LayOut();
        CheckBox(row.Line, 0.0f, 450.0f, 200.0f, 50.0f);
    }

    TEST_CASE("Without any room left, those that fill are gone or at their smallest") {
        WideRow row;
        row.Line.Add<Block>(Vec2f(1200.0f, 10.0f));
        Block& none = AddFilling(row.Line);
        Block& smallest = AddFilling(row.Line);
        smallest.MinWidth = 50.0f;
        Block& noShare = AddFilling(row.Line, 0.0f);

        row.LayOut();
        CHECK(GetWidth(none) + GetWidth(noShare) == 0.0f);
        CheckBox(smallest, 1200.0f, 490.0f, 50.0f, 10.0f);
    }

    TEST_CASE("In the other direction, Fill is as big as the row, and a row in a column fills it") {
        Screen screen;
        Column& column = screen.Add<Column>();
        column.Width = 300.0f;
        column.Height = Size::Fill();
        Row& row = column.Add<Row>();
        row.Width = Size::Fill();
        row.Height = 50.0f;
        Block& block = AddFilling(row);
        block.Height = Size::Fill();
        Block& below = AddFilling(column);
        below.Height = Size::Fill();
        screen.LayOut(s_Window);
        CheckBox(block, 0.0f, 450.0f, 300.0f, 50.0f);
        CheckBox(below, 0.0f, 0.0f, 300.0f, 450.0f);
    }

    TEST_CASE("Fill in a row as wide as its content is as wide as its own content, with a warning") {
        Screen screen;
        Row& row = screen.Add<Row>();
        row.Add<Block>(Vec2f(20.0f, 10.0f));
        Block& block = AddFilling(row);
        WarningLog log;
        screen.LayOut(s_Window);
        CheckBox(row, 0.0f, 490.0f, 30.0f, 10.0f);
        CheckBox(block, 20.0f, 490.0f, 10.0f, 10.0f);
        CHECK(log.Warnings.size() == 1);
    }

    TEST_CASE("A hidden one leaves no gap, and an empty row is as big as its padding") {
        Screen screen;
        Row& row = screen.Add<Row>();
        row.Gap = 10.0f;
        row.Padding = 4.0f;
        row.Add<Block>(Vec2f(20.0f, 20.0f)).IsShown = false;
        row.Add<Block>(Vec2f(20.0f, 20.0f));

        screen.LayOut(s_Window);
        CheckBox(row, 0.0f, 472.0f, 28.0f, 28.0f);

        row.Clear();
        screen.LayOut(s_Window);
        CheckBox(row, 0.0f, 492.0f, 8.0f, 8.0f);
    }

    TEST_CASE("A space pushes the others apart, in a row and in a column, without a warning") {
        WarningLog log;
        WideRow row;
        row.Line.Add<Block>(Vec2f(100.0f, 10.0f));
        row.Line.Add<Space>();
        Block& middle = row.Line.Add<Block>(Vec2f(100.0f, 10.0f));
        row.Line.Add<Space>().Width = Size::Fill(3.0f);
        Block& last = row.Line.Add<Block>(Vec2f(100.0f, 10.0f));

        Column& column = row.Window.Add<Column>();
        column.Height = Size::Fill();
        Space& above = column.Add<Space>();
        Block& below = column.Add<Block>(Vec2f(100.0f, 10.0f));

        row.LayOut();
        CHECK(middle.GetBox().Min.X == doctest::Approx(275.0f));
        CHECK(last.GetBox().Min.X == doctest::Approx(900.0f));
        CheckBox(row.Line, 0.0f, 490.0f, 1000.0f, 10.0f);
        CheckBox(below, 0.0f, 0.0f, 100.0f, 10.0f);

        above.Height = 40.0f;
        row.LayOut();
        CheckBox(below, 0.0f, 450.0f, 100.0f, 10.0f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("A space is a child like the others, so the gaps on both its sides stay") {
        WideRow row;
        row.Line.Gap = 10.0f;
        row.Line.Add<Block>(Vec2f(100.0f, 10.0f));
        Space& space = row.Line.Add<Space>();
        space.Width = 40.0f;
        Block& after = row.Line.Add<Block>(Vec2f(100.0f, 10.0f));

        row.LayOut();
        CheckBox(space, 110.0f, 500.0f, 40.0f, 0.0f);
        CheckBox(after, 160.0f, 490.0f, 100.0f, 10.0f);
    }

    TEST_CASE("A space in a row as wide as its content takes nothing, and a warning says why") {
        WideRow row;
        row.Line.Width = Size::Content();
        row.Line.SetName("Bar");
        row.Line.Add<Block>(Vec2f(100.0f, 10.0f));
        row.Line.Add<Space>().SetName("Middle");
        row.Line.Add<Block>(Vec2f(100.0f, 10.0f));

        WarningLog log;
        row.LayOut();
        CheckBox(row.Line, 0.0f, 490.0f, 200.0f, 10.0f);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Middle wants all the room that is left, but Bar has no Width of its own") != std::string::npos);
    }

    TEST_CASE("A space in a panel or on a screen is empty, without a warning") {
        Screen screen;
        Space& onScreen = screen.Add<Space>();
        Space& inPanel = screen.Add<Panel>().Add<Space>();

        WarningLog log;
        screen.LayOut(s_Window);
        CheckBox(onScreen, 0.0f, 500.0f, 0.0f, 0.0f);
        CheckBox(inPanel, 0.0f, 500.0f, 0.0f, 0.0f);
        CHECK(log.Warnings.empty());
    }
}
