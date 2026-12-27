#include <try_it/stations.h>

#include <try_it/controls.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static constexpr float ListWidth = 700.0f;
    static constexpr float ListHeight = 560.0f;

    static void BuildLongText(StationPage& page, Panel& area) {
        static constexpr int Paragraphs = 40;

        Column& column = AddMiddleColumn(area);
        AddButton(column, "Above").Width = ButtonWidth;

        Scroll& scroll = column.Add<Scroll>();
        scroll.Width = 1100.0f;
        scroll.Height = 480.0f;
        scroll.Back.Color = BoxColor;

        std::string words;
        for (int i = 1; i <= Paragraphs; i++)
            words += std::to_string(i) + ". The ferry leaves at a quarter past, whatever the weather. Whoever is late waits on the pier, reads the same three notices again, and counts the gulls on the roof.\n\n";
        AddWords(scroll, words, WordSize, WordColor).Width = Size::Fill();

        AddButton(column, "Below").Width = ButtonWidth;
    }

    static List& AddList(Widget& parent, const std::string& name, size_t count) {
        List& list = parent.Add<List>();
        list.Width = ListWidth;
        list.Height = ListHeight;
        list.Gap = 4.0f;
        list.GoesAround = true;
        list.Back.Color = BoxColor;

        list.Count = count;
        list.ShowItem = [name](Row& row, size_t index) { AddWords(row, name + " " + std::to_string(index + 1), WordSize, WordColor); };
        list.OnChoose = [name](size_t index) { TryIt::Saw(name + " " + std::to_string(index + 1) + " chosen"); };
        list.OnFocus = [name](size_t index) { TryIt::Saw(name + " " + std::to_string(index + 1) + " has the highlight"); };

        return list;
    }

    static void BuildManyItems(StationPage& page, Panel& area) {
        AddList(AddMiddleColumn(area), "Item", 1000);
    }

    static void BuildItemsOff(StationPage& page, Panel& area) {
        static constexpr size_t Run = 60;
        static constexpr size_t OnInRun = 3;

        AddList(AddMiddleColumn(area), "Item", 1000).ShowItem = [](Row& row, size_t index) {
            const bool isOn = index % Run < OnInRun;
            row.IsEnabled = isOn;
            AddWords(row, "Item " + std::to_string(index + 1) + (isOn ? "" : ", off"), WordSize, WordColor);
        };
    }

    struct ChangingItems {
        std::vector<int> Numbers;
        int Next = 1;
        bool AreLarge = false;
        bool AreChanging = true;
    };

    static void BuildItemsChange(StationPage& page, Panel& area) {
        static constexpr float Seconds = 1.5f;
        static constexpr int AtFirst = 30;
        static constexpr float LargeSize = 48.0f;

        const Ref<ChangingItems> items = CreateRef<ChangingItems>();
        while (items->Next <= AtFirst)
            items->Numbers.push_back(items->Next++);

        Column& column = AddMiddleColumn(area);
        List& list = AddList(column, "Place", 0);
        list.Count = [items] { return items->Numbers.size(); };
        list.ShowItem = [items](Row& row, size_t index) { AddWords(row, "Number " + std::to_string(items->Numbers[index]), items->AreLarge ? LargeSize : WordSize, WordColor); };

        Row& row = AddControlRow(column);
        Toggle& changes = row.Add<Toggle>("Changes by itself");
        changes.Value = true;
        changes.OnChange = [items](bool isOn) { items->AreChanging = isOn; };

        AddButton(row, "One more at the top", [items, &list] {
            items->Numbers.insert(items->Numbers.begin(), items->Next++);
            list.Refresh();
        });
        AddButton(row, "The first one goes", [items, &list] {
            if (!items->Numbers.empty())
                items->Numbers.erase(items->Numbers.begin());
            list.Refresh();
        });
        AddButton(row, "Other height", [items, &list] {
            items->AreLarge = !items->AreLarge;
            list.Refresh();
        });

        page.Every(Seconds, [items, &list] {
            if (!items->AreChanging)
                return;

            const size_t middle = items->Numbers.size() / 2;
            if (items->Next % 2 == 0 && !items->Numbers.empty())
                items->Numbers.erase(items->Numbers.begin() + middle);
            items->Numbers.insert(items->Numbers.begin(), items->Next++);
            TryIt::Saw("The list has changed");
            list.Refresh();
        });
    }

    static void BuildListInScroll(StationPage& page, Panel& area) {
        Row& row = area.Add<Row>();
        row.Place = Place::Center;
        row.Gap = 60.0f;

        Scroll& scroll = row.Add<Scroll>();
        scroll.Width = ListWidth;
        scroll.Height = ListHeight;
        scroll.Back.Color = BoxColor;

        Column& inside = scroll.Add<Column>();
        inside.Width = Size::Fill();
        inside.Gap = UsualGap;
        AddWords(inside, "Words above the list", WordSize, WordColor);
        AddButton(inside, "Above the list").Width = Size::Fill();

        List& inner = AddList(inside, "Inner", 50);
        inner.Width = Size::Fill();
        inner.Height = 300.0f;
        inner.Back.Color = Vec4f(0.2f, 0.12f, 0.3f, 1.0f);

        for (int i = 1; i <= 8; i++)
            AddButton(inside, "Below the list, " + std::to_string(i)).Width = Size::Fill();

        AddList(row, "Outer", 200);
    }

    StationPart MakeScrollStations() {
        const std::vector<TryDevice> all = { TryDevice::Keys, TryDevice::Stick, TryDevice::Mouse };

        return { "3. Scroll and lists", {
            { "LongText", "A long text",
              "Scroll with the wheel, by the bar, with the right stick, and with the arrows from the button above to the one below.",
              "It moves evenly and stops at both ends. The letters stay sharp.",
              all, BuildLongText },
            { "ManyItems", "1000 items",
              "Hold a key, drag the bar to the end and back, turn the wheel fast. Choose one here and there.",
              "No number is missing, and the frames a second stay where they are. The strip says which one was chosen.",
              all, BuildManyItems },
            { "ItemsOff", "Long runs of items that are off",
              "Three are on, then 57 are off. Go down and up by key, one by one and held, also past both ends.",
              "You get from one run to the next, however far it is.",
              all, BuildItemsOff },
            { "ItemsChange", "Items that come, go and change their height",
              "Stand on an item in the middle and watch. Use the buttons below too, and scroll meanwhile.",
              "There is always one highlight, and nothing jumps far away. Do you find it right that it stays at the place, and not with the number?",
              all, BuildItemsChange },
            { "ListInScroll", "A list in a scroll, beside another list",
              "Turn the wheel over the inner list, past its end, and beside it. Walk through all of it by key, and over to the other list.",
              "The inner one scrolls first, and the one around it goes on at its end. The other list never moves along.",
              all, BuildListInScroll }
        } };
    }
}
