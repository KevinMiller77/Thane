#include <try_it/stations.h>

#include <algorithm>

#include <try_it/controls.h>
#include <try_it/real_menu.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    struct Shaken {
        uint32_t Number = 1;
        RandomGenerator Random;
        TimeHandle Shaking;

        std::vector<Widget*> Widgets;
        int Made = 0;
    };

    static constexpr size_t FewestWidgets = 4;
    static constexpr size_t MostWidgets = 18;

    static Widget& AddShaken(StationPage& page, Widget& parent, Shaken& shaken) {
        const std::string name = "Thing " + std::to_string(++shaken.Made);
        switch (shaken.Random.Int(0, 4)) {
            case 0: return AddSlider(parent, name);
            case 1: return AddChoice(parent, name, { "One", "Two", "Three" });
            case 2: return parent.Add<Toggle>(name);
            default: return AddButton(parent, name);
        }
    }

    static void OpenShaken(StationPage& page, Shaken& shaken) {
        Screen& screen = page.AddScreen("Over it");
        screen.TakesFocus = shaken.Random.Int(0, 1) == 1;
        screen.Opening = screen.Closing = { .Seconds = 0.2f, .Offset = { 200.0f, 0.0f }, .Opacity = 0.0f };

        Column& box = screen.Add<Column>();
        box.Place = Place::Right;
        box.Offset = { -80.0f, shaken.Random.Float(-250.0f, 250.0f) };
        box.Padding = Vec2f(24.0f, 24.0f);
        box.Gap = UsualGap;
        box.Back.Color = BoxColor;
        AddWords(box, "This one goes by itself", WordSize, WordColor);
        AddButton(box, "Over it");

        const Ref<TimeHandle> closing = CreateRef<TimeHandle>();
        *closing = page.After(1.5f, [&screen] { screen.Close(); });
        AddButton(box, "Close it", [&screen, closing] {
            closing->Stop();
            screen.Close();
        });
    }

    static std::string ChangeOne(StationPage& page, Widget& parent, Shaken& shaken) {
        std::vector<Widget*>& widgets = shaken.Widgets;
        const size_t which = (size_t)shaken.Random.Int(0, (int)widgets.size() - 1);
        Widget& widget = *widgets[which];
        const std::string name = widget.GetName();

        switch (shaken.Random.Int(0, 7)) {
            case 0:
            case 1:
                if (widgets.size() < MostWidgets)
                    widgets.push_back(&AddShaken(page, parent, shaken));
                return "one more";
            case 2:
                if (widgets.size() <= FewestWidgets)
                    return "nothing";
                widget.Remove();
                widgets.erase(widgets.begin() + which);
                return name + " is removed";
            case 3:
                widget.IsShown = !widget.IsShown.Get();
                return name + " is shown or hidden";
            case 4:
                widget.IsEnabled = !widget.IsEnabled.Get();
                return name + " is on or off";
            case 5:
                widget.Width = shaken.Random.Float(200.0f, 420.0f);
                return name + " has another width";
            case 6:
                page.AnimateValue(widget, &Widget::Offset, Vec2f(shaken.Random.Float(-60.0f, 60.0f), shaken.Random.Float(-40.0f, 40.0f)), { .Seconds = 0.4f, .Ease = Ease::OutBack });
                return name + " moves";
            default:
                OpenShaken(page, shaken);
                return "a screen opens";
        }
    }

    static void StartShaking(StationPage& page, Widget& parent, const Ref<Shaken>& shaken, uint32_t number) {
        static constexpr float Seconds = 0.35f;
        static constexpr int AtFirst = 9;

        shaken->Shaking.Stop();
        shaken->Number = number;
        shaken->Random.Seed(number);
        shaken->Made = 0;
        shaken->Widgets.clear();
        parent.Clear();
        for (int i = 0; i < AtFirst; i++)
            shaken->Widgets.push_back(&AddShaken(page, parent, *shaken));

        shaken->Shaking = page.Every(Seconds, [&page, &parent, shaken] {
            const std::string change = ChangeOne(page, parent, *shaken);
            TryIt::Saw("Shake " + std::to_string(shaken->Number) + ", " + change);
        });
    }

    static void BuildShakeIt(StationPage& page, Panel& area) {
        static constexpr int HighestNumber = 9999;

        const Ref<Shaken> shaken = CreateRef<Shaken>();
        Column& column = area.Add<Column>();
        column.Gap = 30.0f;

        Row& row = AddControlRow(column);
        AddWords(row, [shaken] { return Text("Number " + std::to_string(shaken->Number) + (shaken->Shaking.IsRunning() ? "" : ", not shaking")); }, 32.0f, WordColor);

        Grid& grid = column.Add<Grid>();
        grid.Columns = 3;
        grid.Gap = UsualGap;

        AddButton(row, "Shake it with a new number", [&page, &grid, shaken] { StartShaking(page, grid, shaken, (uint32_t)Random::Int(1, HighestNumber)); });
        AddButton(row, "The same number again", [&page, &grid, shaken] { StartShaking(page, grid, shaken, shaken->Number); });
        AddButton(row, "The next lower number", [&page, &grid, shaken] { StartShaking(page, grid, shaken, std::max(shaken->Number, 2u) - 1); });
        AddButton(row, "Stop", [shaken] { shaken->Shaking.Stop(); });
    }

    StationPart MakePlayStations() {
        const std::vector<TryDevice> all = { TryDevice::Keys, TryDevice::DPad, TryDevice::Stick, TryDevice::Mouse };

        return { "9. Play around", {
            { "RealMenu", "A real menu", "Use it like the menu of any game.", "Nothing surprises you.", all, BuildRealMenu },
            { "ShakeIt", "Shake it",
              "Start it, and use everything that is there while it changes. The same number makes the same changes again.",
              "However wild it gets: one highlight, no key that does nothing, no crash. A change you see is meant, a press that is lost isn't.",
              all, BuildShakeIt }
        } };
    }
}
