#include <try_it/stations.h>

#include <try_it/controls.h>
#include <try_it/opened_menu.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( Button );

    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static void OpenMoving(const std::string& name, const ScreenMotion& motion, const std::function<void(OpenedMenu&)>& onOpen = nullptr) {
        OpenedMenu::Open(name, [motion, onOpen](OpenedMenu& opened, Column& menu) {
            opened.GetScreen().Opening = opened.GetScreen().Closing = motion;
            AddButton(menu, "Counts").Width = ButtonWidth;
            AddSlider(menu, "Hold me").Width = ButtonWidth;
            AddButton(menu, "Close", [&opened] { opened.Close(); }).Width = ButtonWidth;
            opened.CloseOnBack();
            if (onOpen)
                onOpen(opened);
        });
    }

    static void BuildOpenAndClose(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        AddButton(column, "Slides in from the left", [] { OpenMoving("From the left", { .Seconds = 0.3f, .Ease = Ease::OutCubic, .Offset = { -500.0f, 0.0f }, .Opacity = 0.0f }); });
        AddButton(column, "Falls from the top", [] { OpenMoving("From the top", { .Seconds = 0.5f, .Ease = Ease::OutBounce, .Offset = { 0.0f, 600.0f } }); });
        AddButton(column, "Only fades", [] { OpenMoving("Fades", { .Seconds = 0.3f, .Opacity = 0.0f }); });
    }

    static void BuildCloseWhileOpening(StationPage& page, Panel& area) {
        static constexpr float Soon = 0.5f;
        static const ScreenMotion Slowly = { .Seconds = 1.5f, .Ease = Ease::InOutSine, .Offset = { 0.0f, -500.0f }, .Opacity = 0.0f };

        Column& column = AddMiddleColumn(area);
        AddButton(column, "Open slowly", [] { OpenMoving("Slow one", Slowly); });
        AddButton(column, "Closes itself while it opens", [] {
            OpenMoving("Closes itself", Slowly, [](OpenedMenu& opened) { opened.After(Soon, [&opened] { opened.Close(); }); });
        });
        AddButton(column, "Opens another while it opens", [] {
            OpenMoving("First one", Slowly, [](OpenedMenu& opened) { opened.After(Soon, [] { OpenMoving("Second one", Slowly); }); });
        });
        AddButton(column, "Is swapped while it opens", [&page] {
            OpenMoving("Is swapped", Slowly, [](OpenedMenu& opened) { opened.After(Soon, [&opened] { opened.Close(); OpenMoving("Came instead", Slowly); }); });
        });
    }

    static void OpenSettings(const std::function<void()>& onClose = nullptr) {
        OpenedMenu::Open("Settings over everything", [onClose](OpenedMenu& settings, Column& menu) {
            settings.HidesBelow = true;
            AddButton(menu, "Close", [&settings, onClose] {
                if (onClose)
                    onClose();
                settings.Close();
            }).Width = ButtonWidth;
            settings.CloseOnBack();
        });
    }

    static void BuildHiddenWhileClosing(StationPage& page, Panel& area) {
        static constexpr float Soon = 0.5f;
        static const ScreenMotion Slowly = { .Seconds = 3.0f, .Offset = { 0.0f, -500.0f }, .Opacity = 0.0f };

        Column& column = AddMiddleColumn(area);
        AddButton(column, "Settings open while a menu closes", [&page] {
            OpenedMenu::Open("Closes slowly", [&page](OpenedMenu& opened, Column& menu) {
                opened.GetScreen().Closing = Slowly;
                AddButton(menu, "Close", [&page, &opened] {
                    opened.Close();
                    page.After(Soon, [] { OpenSettings(); });
                }).Width = ButtonWidth;
            });
        });
        AddButton(column, "A menu closes below the settings", [] {
            OpenedMenu::Open("Goes below them", [](OpenedMenu& opened, Column& menu) {
                opened.GetScreen().Closing = Slowly;
                AddButton(menu, "Settings", [&opened] { OpenSettings([&opened] { opened.Close(); }); }).Width = ButtonWidth;
            });
        });
    }

    static void BuildEasedLooks(StationPage& page, Panel& area) {
        static constexpr float Seconds = 1.0f;

        Look look;
        look.Back.Color = Vec4f(0.15f, 0.3f, 0.2f, 1.0f);
        look.Focused.Back.Color = Vec4f(0.95f, 0.75f, 0.2f, 1.0f);
        look.Focused.TextColor = Vec4f(0.1f, 0.1f, 0.1f, 1.0f);
        look.Pressed.Back.Color = Vec4f(0.9f, 0.25f, 0.2f, 1.0f);
        look.Disabled.Back.Color = Vec4f(0.3f, 0.3f, 0.3f, 1.0f);
        look.ChangeSeconds = 0.6f;
        look.Ease = Ease::InOutSine;

        const Ref<UIStyle> style = CreateRef<UIStyle>();
        style->SetLook(Str::Button, look);
        page.GetScreen().Style = style;

        Grid& grid = area.Add<Grid>();
        grid.Place = Place::Center;
        grid.Columns = 4;
        grid.Gap = UsualGap;
        for (int i = 1; i <= 12; i++) {
            Button& button = AddButton(grid, "Button " + std::to_string(i));
            button.Width = 280.0f;
            button.Height = 90.0f;
            if (i % 3 == 0)
                page.Every(Seconds, [&button] { button.IsEnabled = !button.IsEnabled.Get(); });
        }
    }

    static void AddMoving(StationPage& page, Widget& parent, int number) {
        Button& button = AddButton(parent, "Moves " + std::to_string(number));
        button.SetName("Moves");
        button.Width = 260.0f;
        page.AnimateValue(button, &Widget::Offset, Vec2f(0.0f, 60.0f), { .Seconds = 0.5f + 0.2f * number, .Ease = Ease::InOutSine, .Times = Forever, .GoesBack = true });
        page.AnimateValue(button, &Widget::Opacity, 0.4f, { .Seconds = 1.1f, .Times = Forever, .GoesBack = true });
    }

    static void BuildAnimated(StationPage& page, Panel& area) {
        static constexpr int Count = 5;

        Column& column = AddMiddleColumn(area);
        column.Gap = 100.0f;
        Row& row = AddControlRow(column);
        for (int i = 1; i <= Count; i++)
            AddMoving(page, row, i);

        Bar& bar = column.Add<Bar>();
        bar.Width = 700.0f;

        Row& controls = AddControlRow(column);
        AddButton(controls, "All go and come anew", [&page, &row] {
            row.Clear();
            for (int i = 1; i <= Count; i++)
                AddMoving(page, row, i);
        });
        AddButton(controls, "Hide or show", [&row] { row.IsShown = !row.IsShown.Get(); });
        AddButton(controls, "Fill the bar", [&page, &bar] {
            page.AnimateValue(bar, &Bar::Value, 1.0f, { .Seconds = 2.0f, .Ease = Ease::OutBack, .From = 0.0f, .OnDone = [] { TryIt::Saw("The bar is full"); } });
        });
        AddButton(controls, "Pause under a menu", [] { OpenMoving("Pause", {}); });
    }

    StationPart MakeMotionStations() {
        return { "5. Motion", {
            { "OpenAndClose", "A screen opened and closed as fast as you can",
              "Open and close each one as fast as you can, with Enter and Escape, or by mouse. Press Counts and hold the slider while it still moves, with the mouse standing still.",
              "No picture stays behind. A press counts where you see the button, also when it moves on before you let go. The slider only changes when the mouse moves.",
              KeysAndMouse, BuildOpenAndClose },
            { "CloseWhileOpening", "Closed while it still opens",
              "Try all four. Open them again while the old picture still goes away.",
              "One that closes early goes away from where it is. Opened again, its old picture is gone at once and it comes in from the start. One that comes instead lies above the one that goes.",
              KeysAndMouse, BuildCloseWhileOpening },
            { "HiddenWhileClosing", "A menu that is hidden while it closes",
              "Try both. In the first, close the menu and wait for the settings. Close them quickly, within two seconds, and once later.",
              "When the settings go, there is only this page. The menu before them never shows up again, not even for a moment.",
              KeysAndMouse, BuildHiddenWhileClosing },
            { "EasedLooks", "Looks that ease",
              "Move over them quickly, press and let go. Every third one goes off and on by itself.",
              "Colors go over softly, the letters together with the button around them, so all words can be read. When you stop, only one is yellow, and each has the color of how it is now.",
              KeysAndMouse, BuildEasedLooks },
            { "Animated", "Widgets that animate, and go on the way",
              "Use the buttons below at any moment, several times quickly.",
              "Under a menu everything stands still and goes on after it. The bar goes a bit too far and ends full.",
              KeysAndMouse, BuildAnimated }
        } };
    }
}
