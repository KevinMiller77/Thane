#include <try_it/all_pages.h>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static constexpr float StripRoom = 100.0f;

    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };

    AllPages::AllPages() : TryState("AllPages") {
        PausesBelow = HidesBelow = true;
    }

    void AllPages::OnDetach() {
        TryIt::End();
    }

    static void AddStation(Widget& parent, const Station& station) {
        Button& button = parent.Add<Button>(station.Title);
        button.Width = Size::Fill();
        button.Spread = Spread::Between;
        button.IsEnabled = TryIt::CanOpen(station);
        button.OnClick = [&station] { TryIt::ShowStation(station); };

        AddWords(button, [&station] { return Text(TryIt::CanOpen(station) ? TryIt::DescribeMarks(station) : "only when started with FULL_SUITE_DEMO=try"); }, 24.0f, White);
    }

    void AllPages::BuildScreens() {
        Column& page = AddScreen("AllPages").Add<Column>();
        page.IsShown = [this] { return HidesBelow || IsOnTop(); };
        page.Width = page.Height = Size::Fill();
        page.Padding = Vec2f(48.0f, 28.0f);
        page.Gap = 16.0f;

        Row& top = page.Add<Row>();
        top.Width = Size::Fill();
        top.Gap = 24.0f;
        top.Align = Align::Center;
        AddWords(top, "TRY IT", 48.0f, Yellow);

        Button& all = top.Add<Button>([] { return Text("Go through all, from: " + TryIt::FindNextUntried().Title); });
        all.StartsFocused = true;
        all.OnClick = [] { TryIt::GoThroughAll(); };
        top.Add<Space>();
        top.Add<Button>("Leave").OnClick = [] { TryIt::Close(); };

        Scroll& scroll = page.Add<Scroll>();
        scroll.Width = scroll.Height = Size::Fill();

        Column& list = scroll.Add<Column>();
        list.Width = Size::Fill();
        list.Gap = 8.0f;
        for (const StationPart& part : GetStationParts()) {
            AddWords(list, part.Title, 34.0f, Yellow);
            for (const Station& station : part.Stations)
                AddStation(list, station);
        }

        page.Add<Panel>().Height = StripRoom;
    }
}
