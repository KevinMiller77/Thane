#include <try_it/stations.h>

#include <cstdio>
#include <utility>

#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static const std::vector<TryDevice> OnlyMouse = { TryDevice::Mouse };

    static constexpr float UsualGap = 12.0f;
    static constexpr float WordSize = 26.0f;

    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f Blue = { 0.13f, 0.2f, 0.36f, 1.0f };
    static const Vec4f Green = { 0.12f, 0.3f, 0.2f, 1.0f };

    static void BuildPressAndLeave(StationPage& page, Panel& area) {
        Row& row = area.Add<Row>();
        row.Place = Place::Center;
        row.Gap = 80.0f;
        for (const char* name : { "Left", "Middle", "Right" }) {
            Button& button = AddButton(row, name);
            button.Width = 340.0f;
            button.Height = 160.0f;
        }
    }

    static void BuildFarSlider(StationPage& page, Panel& area) {
        Column& column = area.Add<Column>();
        column.Place = Place::Center;
        column.Gap = 40.0f;

        const Ref<int> releases = CreateRef<int>(0);
        for (const std::string& name : { "Smooth", "In steps" }) {
            Slider& slider = column.Add<Slider>(name);
            slider.Width = 900.0f;
            slider.Step = name == "Smooth" ? 0.0f : 0.25f;
            slider.OnChange = [name](float value) { TryIt::Saw(name + " is " + std::to_string(value)); };
            slider.OnRelease = [name, releases] { TryIt::Saw(name + " let go, " + std::to_string(++*releases)); };

            AddWords(column, [&slider] { return Text(std::to_string((int)(slider.Value.Get() * 100.0f + 0.5f)) + "%"); }, WordSize, White);
        }

        AddWords(column, [releases] { return Text("Let go: " + std::to_string(*releases)); }, WordSize, White);
        AddButton(column, "Must not light up during a drag");
    }

    static void BuildEdges(StationPage& page, Panel& area) {
        static constexpr float StripLift = 90.0f;

        page.LiftStrip(StripLift);
        Screen& edges = page.AddScreen("Edges");
        for (const auto& [name, place] : { std::pair { "At the left", Place::Left }, std::pair { "In the corner", Place::TopRight }, std::pair { "At the right", Place::Right },
                                           std::pair { "At the bottom", Place::Bottom }, std::pair { "In the other corner", Place::BottomLeft } }) {
            Button& button = AddButton(edges, name);
            button.Place = place;
            button.Height = 70.0f;
            button.OnHover = [name = std::string(name)](bool isHovered) { TryIt::Saw(name + (isHovered ? " hovered" : " left")); };
        }
    }

    static void BuildFirstClick(StationPage& page, Panel& area) {
        Button& button = AddButton(area, "Click me from another app");
        button.Place = Place::Center;
        button.Width = 700.0f;
        button.Height = 260.0f;
    }

    static void BuildTwoScreens(StationPage& page, Panel& area) {
        const auto addScreen = [&](const std::string& name, int layer, const Vec2f& offset, const Vec4f& color) {
            Screen& screen = page.AddScreen(name);
            screen.Layer = layer;

            Column& box = screen.Add<Column>();
            box.Place = Place::Center;
            box.Offset = offset;
            box.Width = 620.0f;
            box.Height = 380.0f;
            box.Padding = Vec2f(30.0f, 24.0f);
            box.Gap = UsualGap;
            box.Back.Color = color;

            AddWords(box, name, WordSize, White);
            for (const char* button : { " one", " two", " three" })
                AddButton(box, name + button).Width = Size::Fill();
        };

        addScreen("Blue, behind", 1, { -200.0f, -40.0f }, Blue);
        addScreen("Green, in front", 2, { 200.0f, -160.0f }, Green);
    }

    static void BuildOtherButtons(StationPage& page, Panel& area) {
        Row& row = area.Add<Row>();
        row.Place = Place::Center;
        row.Gap = 60.0f;

        const Ref<int> clicks = CreateRef<int>(0);
        Button& button = row.Add<Button>([clicks] { return Text("Right or middle click: " + std::to_string(*clicks)); });
        button.Height = 160.0f;
        button.OnClick = [] { TryIt::Saw("Left click"); };
        button.OnOtherClick = [clicks](MouseCode which) { TryIt::Saw(InputCode(which).GetName() + " clicked, " + std::to_string(++*clicks)); };

        Scroll& scroll = row.Add<Scroll>();
        scroll.Direction = ScrollDirection::Both;
        scroll.Width = 800.0f;
        scroll.Height = 420.0f;
        scroll.Back.Color = Blue;

        static constexpr int Rows = 20;
        static constexpr int Columns = 12;
        Grid& grid = scroll.Add<Grid>();
        grid.Columns = Columns;
        grid.Gap = 24.0f;
        for (int i = 0; i < Rows * Columns; i++)
            AddWords(grid, std::string(1, (char)('A' + i % Columns)) + std::to_string(i / Columns + 1), WordSize, White).Width = 90.0f;
    }

    StationPart MakeMouseStations() {
        return { "2. Mouse", {
            { "PressAndLeave", "Press, leave the button, let go",
              "Press a button, move off it and let go there. Also come back before you let go, and let go over another button.",
              "It counts only if you let go over the button on which you pressed.",
              OnlyMouse, BuildPressAndLeave },
            { "FarSlider", "A slider dragged far outside",
              "Drag each slider far out of the window on all sides, shake the mouse there, come back, and let go. Also let go outside.",
              "It follows the mouse the whole time. It lets go exactly once, and doesn't stick to the mouse afterwards.",
              OnlyMouse, BuildFarSlider },
            { "Edges", "Buttons at the edges",
              "Move over each button at the edge and leave the window as fast as you can. Also from fullscreen.",
              "No button stays lit once the mouse is gone.",
              OnlyMouse, BuildEdges },
            { "FirstClick", "The first click from another app",
              "Click into another app, then click right on the button. A few times.",
              "It behaves the same each time, and never counts twice for one click.",
              OnlyMouse, BuildFirstClick },
            { "TwoScreens", "Two screens on top of each other",
              "Click and turn the wheel on the green one, on the blue one, where they overlap, and beside them.",
              "Only the one on top gets it. The game below hears it only beside both.",
              OnlyMouse, BuildTwoScreens, StationBelow::GameKeys },
            { "OtherButtons", "Right and middle button, and the wheel",
              "Click the button with the right and the middle button. Turn the wheel over the letters, up and down, and sideways.",
              "Each click counts once. The letters go the way they do in your browser, in both directions.",
              OnlyMouse, BuildOtherButtons }
        } };
    }
}
