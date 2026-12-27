#include <try_it/stations.h>

#include <array>
#include <cstdio>

#include <try_it/opened_menu.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static const std::vector<TryDevice> KeysAndGamepad = { TryDevice::Keys, TryDevice::DPad, TryDevice::Stick };

    static const std::array<std::string, 8> Fruits = { "Apple", "Banana", "Cherry", "Date", "Elderberry", "Fig", "Grape", "Honeydew" };

    static constexpr float UsualGap = 12.0f;
    static constexpr float ButtonWidth = 360.0f;
    static constexpr float WordSize = 26.0f;

    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };

    static Column& AddMiddleColumn(Widget& parent) {
        Column& column = parent.Add<Column>();
        column.Place = Place::Center;
        column.Gap = UsualGap;

        return column;
    }

    static void AddFruits(Widget& parent) {
        for (const std::string& fruit : Fruits)
            AddButton(parent, fruit).Width = ButtonWidth;
    }

    static std::string DescribeNumber(float number) {
        char text[16] = {};
        std::snprintf(text, sizeof(text), "%.2f", number);

        return text;
    }

    static void BuildColumn(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        column.GoesAround = true;
        AddFruits(column);
    }

    static void BuildGrid(StationPage& page, Panel& area) {
        static constexpr std::array<float, 20> Heights = { 60, 60, 130, 60, 60, 60, 0, 60, 0, 90, 60, 60, 60, 130, 60, 0, 60, 60, 60, 60 };

        Grid& grid = area.Add<Grid>();
        grid.Place = Place::Center;
        grid.Columns = 5;
        grid.Gap = UsualGap;
        for (size_t i = 0; i < Heights.size(); i++) {
            const bool isHole = Heights[i] == 0.0f, isWide = i % 4 != 1, isOff = i == 7 || i == 11;
            if (isHole) {
                grid.Add<Panel>();
                continue;
            }

            Button& button = AddButton(grid, (isOff ? "Off " : "Cell ") + std::to_string(i + 1));
            button.Width = isWide ? 260.0f : 150.0f;
            button.Height = Heights[i];
            button.IsEnabled = !isOff;
        }
    }

    static void BuildOddPlaces(StationPage& page, Panel& area) {
        static const std::array<AABB2D, 9> Boxes = { {
            { { 20.37f, 30.61f }, { 233.33f, 101.7f } }, { { 260.9f, 44.4f }, { 401.13f, 171.25f } }, { { 401.13f, 171.25f }, { 640.5f, 240.75f } },
            { { 700.01f, 10.99f }, { 890.66f, 80.33f } }, { { 95.5f, 260.2f }, { 300.49f, 330.8f } }, { { 330.7f, 300.3f }, { 520.2f, 371.9f } },
            { { 505.1f, 360.6f }, { 760.4f, 430.1f } }, { { 930.6f, 199.9f }, { 1190.2f, 280.4f } }, { { 1000.33f, 400.01f }, { 1200.67f, 470.99f } }
        } };

        for (size_t i = 0; i < Boxes.size(); i++) {
            Button& button = AddButton(area, "Box " + std::to_string(i + 1));
            button.Offset = { 200.0f + Boxes[i].Min.X, -Boxes[i].Min.Y };
            button.Width = Boxes[i].GetSize().X;
            button.Height = Boxes[i].GetSize().Y;
        }
    }

    static void AddSlider(Widget& parent, const std::string& name) {
        Slider& slider = parent.Add<Slider>(name);
        slider.OnChange = [name](float value) { TryIt::Saw(name + " is " + DescribeNumber(value)); };
        slider.OnRelease = [name] { TryIt::Saw(name + " let go"); };
    }

    static Choice& AddChoice(Widget& parent, const std::string& name, const std::vector<Text>& options) {
        Choice& choice = parent.Add<Choice>(name);
        choice.Options = options;
        choice.OnChange = [name, options](size_t option) { TryIt::Saw(name + " is " + options[option].Get()); };

        return choice;
    }

    static void BuildSliders(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        AddButton(column, "Above");
        AddSlider(column, "Loud");
        AddChoice(column, "Size", { "Little", "Middle", "Large" });

        Row& row = column.Add<Row>();
        row.Gap = UsualGap;
        AddButton(row, "Left");
        AddSlider(row, "Between");
        AddChoice(row, "Color", { "Red", "Green", "Blue" });
        AddButton(row, "Right");

        AddSlider(column, "Bright");
        AddButton(column, "Below");
    }

    static void BuildTabs(StationPage& page, Panel& area) {
        Column& column = AddMiddleColumn(area);
        Choice& tabs = AddChoice(column, "", { "Fruits", "Sliders", "Nothing here", "Two" });
        tabs.AsTabs = true;

        const auto addPage = [&](size_t number) -> Column& {
            Column& shown = column.Add<Column>();
            shown.Gap = UsualGap;
            shown.IsShown = [&tabs, number] { return tabs.GetChosen() == number; };

            return shown;
        };

        Column& fruits = addPage(0);
        for (size_t i = 0; i < 4; i++)
            AddButton(fruits, Fruits[i]).Width = ButtonWidth;

        Column& sliders = addPage(1);
        AddSlider(sliders, "Loud");
        AddSlider(sliders, "Bright");

        AddWords(addPage(2), "This page has only words.", WordSize, White);

        Column& two = addPage(3);
        AddButton(two, "One");
        AddButton(two, "Other");
    }

    static void AskQuestion(bool hasWayBack) {
        OpenedMenu::Open(hasWayBack ? "Really? Escape goes back" : "Really? Escape does nothing", [hasWayBack](OpenedMenu& question, Column& menu) {
            AddButton(menu, "Yes", [&question] { question.Close(); });
            AddButton(menu, "No", [&question] { question.Close(); });
            if (hasWayBack)
                question.CloseOnBack();
        });
    }

    static void BuildQuestion(StationPage& page, Panel& area) {
        const Ref<int> backs = CreateRef<int>(0);
        page.GetScreen().OnBack = [backs] { TryIt::Saw("Back in the menu behind, " + std::to_string(++*backs)); };

        Column& column = AddMiddleColumn(area);
        AddWords(column, [backs] { return Text("Back came to this menu: " + std::to_string(*backs)); }, WordSize, White);
        AddButton(column, "Ask, with a way back", [] { AskQuestion(true); });
        AddButton(column, "Ask, without a way back", [] { AskQuestion(false); });
        AddButton(column, "Something else");
    }

    static void OpenShop() {
        OpenedMenu::Open("Shop", [](OpenedMenu& shop, Column& menu) {
            AddButton(menu, "Buy").Width = ButtonWidth;
            AddButton(menu, "Sell").Width = ButtonWidth;
            AddButton(menu, "Leave the shop", [&shop] { shop.Close(); }).Width = ButtonWidth;
            shop.CloseOnBack();
        });
    }

    static void BuildHeldKey(StationPage& page, Panel& area) {
        static constexpr float Seconds = 2.0f;

        Column& column = AddMiddleColumn(area);
        AddButton(column, "Open the shop", OpenShop).Width = ButtonWidth;
        AddButton(column, "Open it in 2 seconds", [&page] { page.After(Seconds, OpenShop); }).Width = ButtonWidth;
    }

    static void BuildFocusGoes(StationPage& page, Panel& area) {
        static constexpr float Seconds = 1.5f;
        static constexpr float Moved = 400.0f;

        Column& column = AddMiddleColumn(area);
        AddButton(column, "Always here").Width = ButtonWidth;
        Button& hides = AddButton(column, "Hides");
        Button& turnsOff = AddButton(column, "Is off at times");
        Button& moves = AddButton(column, "Moves");
        Column& changing = column.Add<Column>();
        AddButton(column, "Always here too").Width = ButtonWidth;

        const Ref<int> count = CreateRef<int>(0);
        page.Every(Seconds, [&hides, &turnsOff, &moves, &changing, count] {
            const bool isOdd = ++*count % 2 == 1;
            hides.IsShown = !isOdd;
            turnsOff.IsEnabled = isOdd;
            moves.Offset = { isOdd ? Moved : 0.0f, 0.0f };

            changing.Clear();
            if (isOdd)
                AddButton(changing, "Is made anew " + std::to_string(*count));
        }, { .StartsAtOnce = true });
    }

    static void BuildAllOff(StationPage& page, Panel& area) {
        static constexpr float Seconds = 2.0f;

        Column& column = AddMiddleColumn(area);
        AddWords(column, "The menu behind", WordSize, White);
        AddButton(column, "Open the menu in front", [] {
            OpenedMenu::Open("The menu in front", [](OpenedMenu& front, Column& menu) {
                const Ref<bool> isOn = CreateRef<bool>(true);
                front.Every(Seconds, [isOn] {
                    *isOn = !*isOn;
                    TryIt::Saw(*isOn ? "All are on" : "All are off");
                });

                for (const std::string& name : { "Bread", "Butter", "Close" }) {
                    Button& button = AddButton(menu, name, [&front, name] {
                        if (name == "Close")
                            front.Close();
                    });
                    button.Width = ButtonWidth;
                    button.IsEnabled = [isOn] { return *isOn; };
                }
            });
        });
        AddButton(column, "Behind, must not count");
    }

    static void OpenDeeper(int depth) {
        OpenedMenu::Open("Menu " + std::to_string(depth), [depth](OpenedMenu& opened, Column& menu) {
            for (const char* name : { "First", "Second", "Third" })
                AddButton(menu, name, [depth] { OpenDeeper(depth + 1); }).Width = ButtonWidth;
            opened.CloseOnBack();
        });
    }

    static void BuildBackToMenu(StationPage& page, Panel& area) {
        Grid& grid = area.Add<Grid>();
        grid.Place = Place::Center;
        grid.Columns = 2;
        grid.Gap = UsualGap;
        for (const std::string& fruit : Fruits)
            AddButton(grid, fruit, [] { OpenDeeper(1); }).Width = ButtonWidth;
    }

    static void BuildMouseAndKeys(StationPage& page, Panel& area) {
        static constexpr int Count = 20;

        Grid& grid = area.Add<Grid>();
        grid.Place = Place::Center;
        grid.Columns = 5;
        grid.Gap = UsualGap;
        for (int i = 1; i <= Count; i++)
            AddButton(grid, "Cell " + std::to_string(i)).Width = 260.0f;
    }

    StationPart MakeKeyStations() {
        return { "1. Keys and gamepad", {
            { "Column", "A plain column",
              "Go up and down one by one, then hold the key. Go on past the last one and the first one.",
              "None is skipped. Held, it waits a moment and then runs at a good speed. It goes round at both ends.",
              KeysAndGamepad, BuildColumn },
            { "Grid", "A grid with holes",
              "Go everywhere, in all four ways, also around the holes and the two that are off.",
              "It goes to the one you would expect. You get to every one that is on, and never get stuck.",
              KeysAndGamepad, BuildGrid },
            { "OddPlaces", "Boxes at odd places",
              "Try to get to all 9 boxes, and back again.",
              "Each one can be reached. It never goes to and fro between two while you press the same way.",
              KeysAndGamepad, BuildOddPlaces },
            { "Sliders", "Sliders and choices between buttons",
              "Change each slider and choice, also by holding the key. Then walk through the row in the middle.",
              "Left and right change the one with the highlight. One you have just come to by left or right changes only with a new press.",
              KeysAndGamepad, BuildSliders },
            { "Tabs", "Tabs, and pages by the shoulder buttons",
              "Change pages with Tab or the shoulder buttons, from the tabs and from inside a page. One page has only words.",
              "There is always one highlight, on the new page or on the tabs.",
              KeysAndGamepad, BuildTabs },
            { "Question", "A question over a menu",
              "Open both questions. Press Escape or the right button a few times, then answer.",
              "With a way back it closes only the question. Without one nothing happens. The number in the menu behind counts only when no question is open.",
              KeysAndGamepad, BuildQuestion },
            { "HeldKey", "A menu that opens while a key is held",
              "Hold Enter or the bottom button on both buttons, and keep holding while the shop opens. Also hold an arrow meanwhile.",
              "Buy has no number until you let go and press again.",
              KeysAndGamepad, BuildHeldKey },
            { "FocusGoes", "The highlighted one goes away",
              "Stand on each of the four in the middle and wait. Every 1.5 seconds they hide, go off, move or are made anew.",
              "The highlight goes to one near it, or moves along. There is always one, and the next key works.",
              KeysAndGamepad, BuildFocusGoes },
            { "AllOff", "All are off for a moment",
              "Open the menu in front. Every 2 seconds all its buttons are off. Press everything all the time.",
              "Nothing behind counts, and the game below hears nothing. When they are on again there is a highlight.",
              KeysAndGamepad, BuildAllOff, true },
            { "BackToMenu", "Back to a menu that was left",
              "Open a menu from any button, go deeper, and come back with Escape or the right button.",
              "Each menu still has its highlight where you left it.",
              KeysAndGamepad, BuildBackToMenu },
            { "MouseAndKeys", "Mouse, then key, then mouse",
              "Change quickly between the mouse and the keys or gamepad. Also press a key while a mouse button is down.",
              "There is never more than one highlight. Keys go on from where the mouse was.",
              KeysAndGamepad, BuildMouseAndKeys }
        } };
    }
}
