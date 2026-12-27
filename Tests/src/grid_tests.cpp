#include <doctest/doctest.h>

#include "warning_log.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    const Vec2f s_Window = { 1000.0f, 500.0f };

    struct GridOfBlocks {
        Screen Window;
        Grid& Cells = Window.Add<Grid>();
        std::vector<Block*> Blocks;

        explicit GridOfBlocks(int count) {
            for (int i = 0; i < count; i++)
                Blocks.push_back(&Cells.Add<Block>(Vec2f(20.0f, 10.0f)));
        }

        void LayOut() { Window.LayOut(s_Window); }
    };
}

TEST_SUITE("Grid") {
    TEST_CASE("It goes from left to right and from the top down, with cells as wide as the widest and rows as high as their highest") {
        GridOfBlocks grid(5);
        grid.Cells.Columns = 2;
        grid.Cells.Gap = 5.0f;
        grid.Cells.Padding = { 10.0f, 20.0f };
        grid.Blocks[1]->Content = { 50.0f, 10.0f };
        grid.Blocks[2]->Content = { 20.0f, 30.0f };

        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 400.0f, 125.0f, 100.0f);
        CheckBox(*grid.Blocks[0], 10.0f, 470.0f, 20.0f, 10.0f);
        CheckBox(*grid.Blocks[1], 65.0f, 470.0f, 50.0f, 10.0f);
        CheckBox(*grid.Blocks[2], 10.0f, 435.0f, 20.0f, 30.0f);
        CheckBox(*grid.Blocks[3], 65.0f, 455.0f, 20.0f, 10.0f);
        CheckBox(*grid.Blocks[4], 10.0f, 420.0f, 20.0f, 10.0f);
    }

    TEST_CASE("With a width of its own, the columns share it") {
        GridOfBlocks grid(3);
        grid.Cells.Columns = 3;
        grid.Cells.Gap = 20.0f;
        grid.Cells.Width = 340.0f;
        grid.Blocks[1]->Width = Size::Fill();

        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 490.0f, 340.0f, 10.0f);
        CheckBox(*grid.Blocks[1], 120.0f, 490.0f, 100.0f, 10.0f);
        CHECK(grid.Blocks[2]->GetBox().Min.X == doctest::Approx(240.0f));
    }

    TEST_CASE("Each child is at its own place in its cell") {
        GridOfBlocks grid(2);
        grid.Cells.Columns = 2;
        grid.Cells.Width = 200.0f;
        grid.Blocks[0]->Content = { 20.0f, 50.0f };
        grid.Blocks[1]->Place = Place::BottomRight;

        grid.LayOut();
        CheckBox(*grid.Blocks[1], 180.0f, 450.0f, 20.0f, 10.0f);
    }

    TEST_CASE("CellWidth puts as many in a row as fit") {
        GridOfBlocks grid(5);
        grid.Cells.CellWidth = 100.0f;
        grid.Cells.Gap = 10.0f;

        const std::pair<float, size_t> widths[] = { { 320.0f, 3 }, { 319.0f, 2 }, { 50.0f, 1 } };
        for (const auto& [width, columns] : widths) {
            grid.Cells.Width = width;
            grid.LayOut();
            CHECK(grid.Blocks[columns - 1]->GetBox().Max.Y == doctest::Approx(500.0f));
            CHECK(grid.Blocks[columns]->GetBox().Min.X == 0.0f);
            CHECK(grid.Blocks[columns]->GetBox().Max.Y == doctest::Approx(480.0f));
        }

        grid.Cells.Width = Size::Content();
        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 490.0f, 540.0f, 10.0f);

        grid.Cells.MaxWidth = 330.0f;
        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 470.0f, 320.0f, 30.0f);
    }

    TEST_CASE("Fill is as big as the cell, and rows with one that fills share the height that is left") {
        WarningLog log;
        GridOfBlocks grid(3);
        grid.Cells.CellWidth = 100.0f;
        grid.Cells.MaxWidth = 200.0f;
        grid.Cells.Height = 310.0f;
        grid.Blocks[0]->Width = Size::Fill();
        grid.Blocks[0]->Height = Size::Fill();

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 200.0f, 100.0f, 300.0f);
        CheckBox(*grid.Blocks[1], 100.0f, 490.0f, 20.0f, 10.0f);
        CheckBox(*grid.Blocks[2], 0.0f, 190.0f, 20.0f, 10.0f);

        grid.Blocks[2]->Height = Size::Fill(2.0f);
        grid.LayOut();
        CheckBox(*grid.Blocks[2], 0.0f, 190.0f, 20.0f, 620.0f / 3.0f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("The gaps come off the height that rows share, and the largest share in a row counts") {
        GridOfBlocks grid(4);
        grid.Cells.Columns = 2;
        grid.Cells.Gap = 10.0f;
        grid.Cells.Height = 310.0f;
        grid.Blocks[0]->Height = Size::Fill();
        grid.Blocks[1]->Height = Size::Fill(2.0f);
        grid.Blocks[2]->Height = Size::Fill();

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 300.0f, 20.0f, 200.0f);
        CheckBox(*grid.Blocks[1], 30.0f, 300.0f, 20.0f, 200.0f);
        CheckBox(*grid.Blocks[2], 0.0f, 190.0f, 20.0f, 100.0f);
    }

    TEST_CASE("A row is as high as the smallest height of one that fills, also with too little room") {
        GridOfBlocks grid(2);
        grid.Cells.Height = 100.0f;
        grid.Blocks[0]->Height = Size::Fill();
        grid.Blocks[0]->MinHeight = 80.0f;
        grid.Blocks[1]->Height = 50.0f;

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 420.0f, 20.0f, 80.0f);
        CheckBox(*grid.Blocks[1], 0.0f, 370.0f, 20.0f, 50.0f);
    }

    TEST_CASE("What a row can't use because of the largest height goes to the others") {
        GridOfBlocks grid(2);
        grid.Cells.Height = 300.0f;
        for (Block* block : grid.Blocks)
            block->Height = Size::Fill();
        grid.Blocks[0]->MaxHeight = 50.0f;

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 450.0f, 20.0f, 50.0f);
        CheckBox(*grid.Blocks[1], 0.0f, 200.0f, 20.0f, 250.0f);
    }

    TEST_CASE("The height of a row comes from the width of its cells") {
        Screen screen;
        Grid& grid = screen.Add<Grid>();
        grid.Columns = 2;
        Wrapped& first = grid.Add<Wrapped>();
        grid.Add<Wrapped>();

        screen.LayOut(s_Window);
        CheckBox(grid, 0.0f, 490.0f, 240.0f, 10.0f);

        grid.Width = 120.0f;
        screen.LayOut(s_Window);
        CheckBox(grid, 0.0f, 480.0f, 120.0f, 20.0f);
        CheckBox(first, 0.0f, 480.0f, 60.0f, 20.0f);
    }

    TEST_CASE("Fill in a grid as big as its content is as big as its own content, with a warning") {
        WarningLog log;
        GridOfBlocks grid(2);
        grid.Blocks[0]->Width = Size::Fill();
        grid.Blocks[1]->Content = { 60.0f, 10.0f };

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 490.0f, 20.0f, 10.0f);
        CHECK(log.Warnings.size() == 1);
    }

    TEST_CASE("With Height = Fill a cell is as high as its row, which the other cells make") {
        WarningLog log;
        GridOfBlocks grid(5);
        grid.Cells.Columns = 2;
        grid.Cells.Gap = 5.0f;
        for (int i : { 0, 3 })
            grid.Blocks[i]->Height = Size::Fill();
        grid.Blocks[0]->Content = { 20.0f, 90.0f };
        grid.Blocks[1]->Content = { 20.0f, 30.0f };
        grid.Blocks[3]->MinHeight = 25.0f;

        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 470.0f, 20.0f, 30.0f);
        CheckBox(*grid.Blocks[1], 25.0f, 470.0f, 20.0f, 30.0f);
        CheckBox(*grid.Blocks[2], 0.0f, 455.0f, 20.0f, 10.0f);
        CheckBox(*grid.Blocks[3], 25.0f, 440.0f, 20.0f, 25.0f);
        CheckBox(grid.Cells, 0.0f, 425.0f, 45.0f, 75.0f);

        grid.Blocks[0]->MaxHeight = 20.0f;
        grid.Blocks[0]->Place = Place::BottomLeft;
        grid.LayOut();
        CheckBox(*grid.Blocks[0], 0.0f, 470.0f, 20.0f, 20.0f);
        CHECK(log.Warnings.empty());

        grid.Blocks[4]->Height = Size::Fill();
        grid.LayOut();
        CheckBox(*grid.Blocks[4], 0.0f, 425.0f, 20.0f, 10.0f);
        CHECK(log.Warnings.size() == 1);
    }

    TEST_CASE("A widget of a game that says itself that it wants to fill has the height of its row too, also with CellWidth") {
        struct FillingBlock : Block {
            using Block::Block;
            Size GetWantedSize(int axis) const override { return axis == Y ? Size::Fill() : Block::GetWantedSize(axis); }
        };

        WarningLog log;
        GridOfBlocks grid(3);
        SUBCASE("Columns") { grid.Cells.Columns = 2; }
        SUBCASE("CellWidth") {
            grid.Cells.CellWidth = 20.0f;
            grid.Cells.Width = 45.0f;
        }
        Block& filling = grid.Cells.Add<FillingBlock>(Vec2f(20.0f, 5.0f));
        grid.Blocks[2]->Content = { 20.0f, 30.0f };

        for (int i = 0; i < 2; i++) {
            grid.LayOut();
            CheckBox(filling, 20.0f, 460.0f, 20.0f, 30.0f);
        }
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("What is in a cell that fills its row can fill it too") {
        WarningLog log;
        Screen screen;
        Grid& grid = screen.Add<Grid>();
        grid.Columns = 2;
        grid.Add<Block>(Vec2f(20.0f, 60.0f));
        Column& card = grid.Add<Column>();
        card.Height = Size::Fill();
        card.Add<Block>(Vec2f(20.0f, 10.0f));
        card.Add<Space>();
        Block& price = card.Add<Block>(Vec2f(20.0f, 10.0f));

        screen.LayOut(s_Window);
        CheckBox(price, 20.0f, 440.0f, 20.0f, 10.0f);
        CHECK(log.Warnings.empty());
    }

    TEST_CASE("Hidden ones leave no cell empty, no columns count as one, and an empty grid is as big as its padding") {
        GridOfBlocks grid(3);
        grid.Cells.Columns = 0;
        grid.Cells.Padding = 6.0f;
        grid.Blocks[0]->IsShown = false;

        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 468.0f, 32.0f, 32.0f);
        CheckBox(*grid.Blocks[1], 6.0f, 484.0f, 20.0f, 10.0f);

        grid.Cells.Clear();
        grid.LayOut();
        CheckBox(grid.Cells, 0.0f, 488.0f, 12.0f, 12.0f);
    }
}
