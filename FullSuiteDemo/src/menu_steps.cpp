#include <director.h>
#include <show_input.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Menus[] = "21. Menus";
    }

    Str( ShowMenus );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float OpenSeconds = 0.1f;
    static constexpr float CloseSeconds = 0.6f;

    static constexpr float ItemCount = 1000;
    static constexpr int GridColumns = 4;
    static constexpr int ScrollButtons = 30;

    static const Vec4f MenuColor = { 0.13f, 0.2f, 0.36f, 1.0f };

    struct MenuFacts {
        int Clicks = 0;
        int ClicksWhenOff = 0;
        int ClicksOfLast = 0;

        bool IsOn = false;
        float Volume = 0.5f;
        size_t Chosen = 0;

        int Cell = -1;
        int Row = -1;
        std::set<size_t> MadeItems;
        int ChosenItem = -1;
        int FocusedItem = -1;

        Widget* Last = nullptr;
        Widget* View = nullptr;
    };

    static Column& AddMenuColumn(Screen& screen) {
        Column& column = screen.Add<Column>();
        column.Place = Place::TopLeft;
        column.Offset = { 120.0f, -70.0f };
        column.Padding = Vec2f(28.0f, 24.0f);
        column.Gap = 12.0f;
        column.Back.Color = MenuColor;

        return column;
    }

    static Button& AddMenuButton(Widget& parent, const std::string& words, const std::function<void()>& onClick) {
        Button& button = parent.Add<Button>(words);
        button.OnClick = onClick;

        return button;
    }

    static void BuildControls(Screen& screen, const Ref<MenuFacts>& facts) {
        screen.Closing = { .Seconds = CloseSeconds, .Offset = { 0.0f, -80.0f }, .Opacity = 0.0f };
        screen.OnBack = [] { CloseShownMenus(); };

        Column& column = AddMenuColumn(screen);
        column.GoesAround = true;
        AddMenuButton(column, "Count", [facts] { facts->Clicks++; }).StartsFocused = true;
        AddMenuButton(column, "This one is off", [facts] { facts->ClicksWhenOff++; }).IsEnabled = false;

        Toggle& toggle = column.Add<Toggle>("On or off");
        toggle.OnChange = [facts](bool isOn) { facts->IsOn = isOn; };

        Slider& slider = column.Add<Slider>("Volume");
        slider.Width = 700.0f;
        slider.Value = 0.5f;
        slider.OnChange = [facts](float value) { facts->Volume = value; };

        Bar& bar = column.Add<Bar>([facts] { return facts->Volume; });
        bar.Width = 700.0f;
        bar.Height = 16.0f;
        bar.Fill.Color = Vec4f(1.0f, 0.85f, 0.35f, 1.0f);
        bar.Back.Color = Vec4f(0.05f, 0.07f, 0.11f, 1.0f);

        Choice& choice = column.Add<Choice>("Size");
        choice.Options = { "Small", "Usual", "Large" };
        choice.OnChange = [facts](size_t option) { facts->Chosen = option; };

        facts->Last = &AddMenuButton(column, "The last one", [facts] { facts->ClicksOfLast++; });
    }

    static void BuildGridAndScroll(Screen& screen, const Ref<MenuFacts>& facts) {
        Column& column = AddMenuColumn(screen);
        Grid& grid = column.Add<Grid>();
        grid.Columns = GridColumns;
        grid.Width = 830.0f;
        grid.Gap = 10.0f;
        for (int i = 0; i < GridColumns * 2; i++)
            AddMenuButton(grid, "Cell " + std::to_string(i + 1), [facts, i] { facts->Cell = i + 1; }).StartsFocused = i == 0;

        Scroll& scroll = column.Add<Scroll>();
        scroll.Width = 830.0f;
        scroll.Height = 360.0f;
        scroll.Back.Color = Vec4f(0.05f, 0.07f, 0.11f, 1.0f);
        facts->View = &scroll;

        Column& rows = scroll.Add<Column>();
        rows.Gap = 8.0f;
        for (int i = 0; i < ScrollButtons; i++)
            facts->Last = &AddMenuButton(rows, "Row " + std::to_string(i + 1), [facts, i] { facts->Row = i + 1; });
    }

    static void BuildLongList(Screen& screen, const Ref<MenuFacts>& facts) {
        List& list = AddMenuColumn(screen).Add<List>();
        list.Width = 700.0f;
        list.Height = 560.0f;
        list.Gap = 4.0f;
        list.Count = static_cast<size_t>(ItemCount);
        list.ShowItem = [facts](Row& row, size_t index) {
            facts->MadeItems.insert(index);
            row.Add<Label>("Item " + std::to_string(index + 1));
        };
        list.OnChoose = [facts](size_t index) { facts->ChosenItem = static_cast<int>(index) + 1; };
        list.OnFocus = [facts](size_t index) { facts->FocusedItem = static_cast<int>(index) + 1; };
    }

    static bool IsInside(const Widget& widget, const Widget& view) {
        return widget.GetBox().Min.Y >= view.GetBox().Min.Y - 1.0f && widget.GetBox().Max.Y <= view.GetBox().Max.Y + 1.0f;
    }

    void Director::Tap(const Words& words, KeyCode key, int times) {
        static constexpr float BetweenTaps = 0.05f;

        for (int i = 0; i < times; i++) {
            Do(words, 0.0f, [key] { SendKey(key, true); });
            Watch(words, BetweenTaps);
            Do(words, 0.0f, [key] { SendKey(key, false); });
            Watch(words, BetweenTaps);
        }
    }

    // After the mouse the first key only shows the highlight, so all menus begin the same way whoever used what before
    void Director::ShowMenu(const Words& words, const std::function<void(Screen&)>& build) {
        Do(words, 0.0f, [build] {
            CloseShownMenus();
            SendMouse({ 4.0f, 4.0f });
            SendMouse({ 5.0f, 5.0f });
            AppStates::Push(CreateRef<ShownMenu>(build));
        });
        Watch(words, OpenSeconds);
        Tap(words, KeyCode::Down, 1);
    }

    void Director::WriteMenus() {
        const Words menus = { Titles::Menus, "Menus, used by keys and the mouse. The show sends them where the keyboard sends them too.", "scenes/Show/ShowMenus.thicket" };
        OpenScene(menus, Str::ShowMenus);
        WaitForFade(menus);
        WriteControls();
        WriteGridAndScroll();
        WriteLongList();
    }

    void Director::WriteControls() {
        const Ref<MenuFacts> facts = CreateRef<MenuFacts>();
        const Words keys = { Titles::Menus, "Enter presses the button with the highlight. Down goes on, over the one that is off, to the switch.", "button.OnClick = [] { ... };" };
        ShowMenu(keys, [facts](Screen& screen) { BuildControls(screen, facts); });
        Tap(keys, KeyCode::Enter, 2);
        Check(keys, ReadSeconds, "Two presses are two clicks", [facts] { return facts->Clicks == 2; });
        Tap(keys, KeyCode::Down, 1);
        Tap(keys, KeyCode::Enter, 1);
        Check(keys, ReadSeconds, "What is off is passed over", [facts] { return facts->IsOn && facts->Clicks == 2 && facts->ClicksWhenOff == 0; });

        const Words sideways = { Titles::Menus, "Right moves the slider twice by a twentieth, and the bar with it. Then right again on the choice.", "slider.KeyStep = 0.05f;" };
        Tap(sideways, KeyCode::Down, 1);
        Tap(sideways, KeyCode::Right, 2);
        Check(sideways, ReadSeconds, "The slider goes from 0.5 to 0.6", [facts] { return IsNear(facts->Volume, 0.6f, 0.001f); });
        Tap(sideways, KeyCode::Down, 1);
        Tap(sideways, KeyCode::Right, 5);
        Check(sideways, ReadSeconds, "The choice stops at its last option", [facts] { return facts->Chosen == 2 && IsNear(facts->Volume, 0.6f, 0.001f); });

        const Words around = { Titles::Menus, "Twice down from there goes around the end, back to the first button.", "column.GoesAround = true;" };
        Tap(around, KeyCode::Down, 2);
        Tap(around, KeyCode::Enter, 1);
        Check(around, ReadSeconds, "Down goes around to the first", [facts] { return facts->Clicks == 3 && facts->ClicksOfLast == 0; });

        const Words mouse = { Titles::Menus, "The mouse goes to the last button and clicks. Then it presses there, and lets go somewhere else.", "" };
        const auto click = [this, &mouse](const std::function<Vec2f()>& from, const std::function<Vec2f()>& to) {
            Do(mouse, 0.0f, [from] { SendMouse(from()); });
            Watch(mouse, OpenSeconds);
            Do(mouse, 0.0f, [] { SendMouseButton(true); });
            Watch(mouse, OpenSeconds);
            Do(mouse, 0.0f, [to] { SendMouse(to()); });
            Watch(mouse, OpenSeconds);
            Do(mouse, 0.0f, [] { SendMouseButton(false); });
            Watch(mouse, OpenSeconds);
        };
        const auto onLast = [facts] { return FindInWindow(*facts->Last); };
        click(onLast, onLast);
        Check(mouse, ReadSeconds, "A click is heard where the mouse is", [facts] { return facts->ClicksOfLast == 1 && facts->Clicks == 3; });
        click(onLast, [] { return Vec2f(5.0f, 5.0f); });
        Check(mouse, ReadSeconds, "Let go elsewhere is no click", [facts] { return facts->ClicksOfLast == 1; });

        const Words close = { Titles::Menus, "Escape closes the menu. Its picture still flies away, but it takes no more presses.", "screen.Closing = { .Seconds = 0.6f, .Opacity = 0.0f };" };
        Tap(close, KeyCode::Down, 1);
        Tap(close, KeyCode::Escape, 1);
        Do(close, 0.0f, [facts] { facts->Clicks = facts->ClicksOfLast = 0; });
        Tap(close, KeyCode::Enter, 2);
        Check(close, ReadSeconds, "Escape closes it at once", [facts] { return !AppStates::Has<ShownMenu>() && facts->Clicks == 0 && facts->ClicksOfLast == 0; });
    }

    void Director::WriteGridAndScroll() {
        const Ref<MenuFacts> facts = CreateRef<MenuFacts>();
        const Words grid = { Titles::Menus, "Twice right and once down in a grid of four columns. That is the seventh.", "grid.Columns = 4;" };
        ShowMenu(grid, [facts](Screen& screen) { BuildGridAndScroll(screen, facts); });
        Tap(grid, KeyCode::Right, 2);
        Tap(grid, KeyCode::Down, 1);
        Tap(grid, KeyCode::Enter, 1);
        Check(grid, ReadSeconds, "Right, right, down is the seventh", [facts] { return facts->Cell == 7; });

        const Words scroll = { Titles::Menus, "Further down there are 30 rows, more than there is room for. The view goes along with the highlight.", "column.Add<Scroll>();" };
        Check(scroll, 0.0f, "The last row begins out of view", [facts] { return !IsInside(*facts->Last, *facts->View); });
        Tap(scroll, KeyCode::Down, ScrollButtons);
        Tap(scroll, KeyCode::Enter, 1);
        Check(scroll, ReadSeconds, "The view follows the highlight", [facts] { return facts->Row == ScrollButtons && IsInside(*facts->Last, *facts->View); });
    }

    void Director::WriteLongList() {
        const Ref<MenuFacts> facts = CreateRef<MenuFacts>();
        const Words list = { Titles::Menus, "A list of 1000. It only makes what is seen. 20 times down, and Enter.", "list.Count = 1000;" };
        ShowMenu(list, [facts](Screen& screen) { BuildLongList(screen, facts); });
        Check(list, ReadSeconds, "Few of the 1000 are made", [facts] { return facts->MadeItems.size() > 5 && facts->MadeItems.size() < 40; });
        Tap(list, KeyCode::Down, 20);
        Check(list, 0.0f, "The game is told where the highlight is", [facts] { return facts->FocusedItem == 21 && facts->ChosenItem == -1; });
        Tap(list, KeyCode::Enter, 1);
        Check(list, ReadSeconds, "Enter chooses that one", [facts] { return facts->ChosenItem == 21; });

        const Words held = { Titles::Menus, "Down is held for two seconds. It goes on by itself, and fast.", "" };
        Do(held, 0.0f, [] { SendKey(KeyCode::Down, true); });
        Watch(held, 2.0f);
        Do(held, 0.0f, [] { SendKey(KeyCode::Down, false); });
        Watch(held, OpenSeconds);
        const Ref<int> stoppedAt = CreateRef<int>(0);
        Do(held, 0.0f, [facts, stoppedAt] { *stoppedAt = facts->FocusedItem; });
        Watch(held, 0.5f);
        Check(held, ReadSeconds, "A held key goes on, and stops when let go", [facts, stoppedAt] { return *stoppedAt > 26 && facts->FocusedItem == *stoppedAt; });
        Do(held, 0.0f, [] { CloseShownMenus(); });
        Watch(held, OpenSeconds);
    }
}
