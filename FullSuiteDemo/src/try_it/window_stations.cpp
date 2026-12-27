#include <try_it/stations.h>

#include <array>

#include <try_it/controls.h>
#include <try_it/opened_menu.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static Ref<Window> GetWindow() {
        return Application::Get()->GetWindow();
    }

    static void BuildWindowSize(StationPage& page, Panel& area) {
        static constexpr float StripLift = 90.0f;
        static const std::array<Vec2u, 5> Sizes = { Vec2u(1280, 720), Vec2u(420, 260), Vec2u(1500, 400), Vec2u(520, 800), Vec2u(1000, 1000) };

        const uint32_t width = GetWindow()->GetWidth(), height = GetWindow()->GetHeight();
        page.OnLeave = [width, height] {
            if (GetWindow()->IsWindowed())
                GetWindow()->SetWindowSize(width, height);
        };

        page.LiftStrip(StripLift);
        Screen& corners = page.AddScreen("Corners");
        for (const auto& [name, place] : { std::pair { "Left", Place::Left }, std::pair { "Top right", Place::TopRight }, std::pair { "Right", Place::Right },
                                           std::pair { "Bottom left", Place::BottomLeft }, std::pair { "Bottom", Place::Bottom }, std::pair { "Bottom right", Place::BottomRight } })
            AddButton(corners, name).Place = place;

        Column& column = AddMiddleColumn(area);
        AddWords(column, [] { return Text("The window is " + std::to_string(GetWindow()->GetWidth()) + " x " + std::to_string(GetWindow()->GetHeight()) + (GetWindow()->IsWindowed() ? "" : ", fullscreen")); }, WordSize, WordColor);
        for (const Vec2u& size : Sizes)
            AddButton(column, std::to_string(size.X) + " x " + std::to_string(size.Y), [size] { GetWindow()->SetWindowSize(size.X, size.Y); }).Width = ButtonWidth;
        AddButton(column, "Fullscreen and back", [] { GetWindow()->ToggleFullscreen(); }).Width = ButtonWidth;
    }

    static void BuildUIScale(StationPage& page, Panel& area) {
        static constexpr std::array<UIFit, 3> Fits = { UIFit::Height, UIFit::Width, UIFit::Both };

        const UISettings before = UISettings::GetCurrent();
        page.OnLeave = [before] { UISettings::Use(before); };

        Column& column = AddMiddleColumn(area);
        Slider& scale = AddSlider(column, "Scale of the UI");
        scale.Min = 0.4f;
        scale.Max = 1.6f;
        scale.Value = before.Scale;
        scale.OnChange = [](float value) {
            UISettings settings = UISettings::GetCurrent();
            settings.Scale = value;
            UISettings::Use(settings);
        };

        AddChoice(column, "What always fits", { "The height", "The width", "Both" }).OnChange = [](size_t option) {
            UISettings settings = UISettings::GetCurrent();
            settings.Fit = Fits[option];
            UISettings::Use(settings);
        };

        Grid& grid = column.Add<Grid>();
        grid.Columns = 4;
        grid.Gap = UsualGap;
        for (int i = 1; i <= 12; i++)
            AddButton(grid, "Cell " + std::to_string(i));
    }

    static std::string DescribeHeld() {
        std::string held;
        for (KeyCode key : Input::GetHeldKeys())
            held += " " + InputCode(key).GetName();
        for (MouseCode button : Input::GetHeldMouseButtons())
            held += " " + InputCode(button).GetName();

        return "Held now:" + (held.empty() ? " nothing" : held);
    }

    static void BuildOtherApp(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        AddWords(column, [] { return Text(DescribeHeld()); }, 36.0f, WordColor);
        AddSlider(column, "Drag me, or hold right on me").Width = 700.0f;
        for (int i = 1; i <= 6; i++)
            AddButton(column, "Button " + std::to_string(i)).Width = ButtonWidth;
    }

    static void BuildGamepadsPlugged(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        AddWords(column, [] { return Text(TryIt::DescribeGamepads()); }, 32.0f, WordColor);
        AddWords(column, "These pictures follow the last one used:  {UIAccept}  {UIBack}  {UINext}", 32.0f, WordColor);

        Grid& grid = column.Add<Grid>();
        grid.Columns = 4;
        grid.Gap = UsualGap;
        for (int i = 1; i <= 12; i++)
            AddButton(grid, "Cell " + std::to_string(i));
        AddSlider(column, "Loud");
    }

    StationPart MakeWindowStations() {
        return { "7. The window", {
            { "WindowSize", "Any size, fullscreen and back",
              "Use the buttons, and drag the window to any size too. Go to fullscreen and back, also while a button is lit.",
              "The buttons at the edges stay at the edges, and the mouse hits what it points at. In a narrow window things may lie on top of each other.",
              KeysAndMouse, BuildWindowSize },
            { "UIScale", "The scale of the UI changed in an open menu",
              "Drag the scale by mouse, then change it by key. Click some cells at each scale.",
              "The highlight and the mouse are where the picture is. The knob may run away under the mouse, but never shakes.",
              KeysAndMouse, BuildUIScale },
            { "OtherApp", "Another app comes to the front while a key is held",
              "Hold an arrow, or drag the slider, and change to another app by Command and Tab or Alt and Tab. Let go there and come back.",
              "Nothing is held when you come back, no button runs on, and the slider has let go.",
              KeysAndMouse, BuildOtherApp },
            { "GamepadsPlugged", "A gamepad unplugged and plugged in, two at once",
              "Unplug it while you hold a direction, and plug it in again. Use two at the same time, also of two makers.",
              "Nothing runs on without the gamepad. Afterwards it works at once, and both of them do.",
              { TryDevice::DPad, TryDevice::Stick }, BuildGamepadsPlugged }
        } };
    }
}
