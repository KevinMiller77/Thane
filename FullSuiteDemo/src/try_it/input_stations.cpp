#include <try_it/stations.h>

#include <algorithm>
#include <array>
#include <map>
#include <set>

#include <try_it/controls.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( FunctionMarksActionSet );
    Str( MarksActionSet         );

    Str( TryPress     );
    Str( TryHold      );
    Str( TryTap       );
    Str( TryDoubleTap );
    Str( TryRepeat    );
    Str( TryToggle    );

    Str( TryLower     );
    Str( TryUpper     );

    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };
    static const std::vector<TryDevice> Gamepad = { TryDevice::DPad, TryDevice::Stick };
    static const std::vector<TryDevice> All = { TryDevice::Keys, TryDevice::DPad, TryDevice::Stick, TryDevice::Mouse };

    static const Vec4f HeldColor = { 0.25f, 0.65f, 0.3f, 1.0f };
    static const Vec4f UntriedColor = { 0.16f, 0.17f, 0.2f, 1.0f };

    static const std::vector<GamepadCode> GamepadButtons = {
        GamepadCode::South, GamepadCode::East, GamepadCode::West, GamepadCode::North, GamepadCode::Start, GamepadCode::Select,
        GamepadCode::LeftShoulder, GamepadCode::RightShoulder, GamepadCode::LeftTrigger, GamepadCode::RightTrigger,
        GamepadCode::LeftStickPress, GamepadCode::RightStickPress, GamepadCode::TouchpadPress,
        GamepadCode::DPadUp, GamepadCode::DPadDown, GamepadCode::DPadLeft, GamepadCode::DPadRight
    };

    static std::string GetWatchingAction(const InputCode& input) {
        return "Holds " + input.GetName();
    }

    static void AddWatchingActions(ActionSet& set, const std::vector<InputCode>& inputs, ActionKind kind = ActionKind::Button) {
        for (const InputCode& input : inputs)
            set.Add(Action(GetWatchingAction(input), kind, { input }));
    }

    static Ref<ActionSet> GetFunctionMarks() {
        return AssetManager::Load<ActionSet>(Str::FunctionMarksActionSet);
    }

    // Asks an action for each input, so the page shows what a game hears and not what the system sends
    class InputWatch {
    public:
        explicit InputWatch(const std::vector<InputCode>& inputs) {
            std::vector<std::string> names;
            std::ranges::transform(inputs, std::back_inserter(names), GetWatchingAction);
            m_Started = Actions::Listen(names, ActionMoment::Started, [this](const ActionEvent& action) { m_Tried.insert(action.Name); });
        }

        Vec4f GetColor(const InputCode& input) const {
            const std::string action = GetWatchingAction(input);
            return Actions::IsHeld(action) ? HeldColor : m_Tried.contains(action) ? BoxColor : UntriedColor;
        }

    private:
        std::set<std::string> m_Tried;
        Listener m_Started;
    };

    static Panel& AddInputBox(Widget& parent, const Ref<InputWatch>& watch, const InputCode& input, const Vec2f& size, const Live<Text>& words) {
        Panel& box = parent.Add<Panel>();
        box.Width = size.X;
        box.Height = size.Y;
        box.Padding = Vec2f(4.0f, 0.0f);
        box.Back.Color = [watch, input] { return std::optional<Vec4f>(watch->GetColor(input)); };

        Label& label = AddWords(box, words, 20.0f, WordColor);
        label.Place = Place::Center;
        label.MaxWidth = size.X - 8.0f;
        label.MaxLines = 1;
        label.Overflow = TextOverflow::Shrink;

        return box;
    }

    struct DrawnKey {
        KeyCode Key;
        float Width = 1.0f;
    };

    using DrawnRows = std::vector<std::vector<DrawnKey>>;

    static const DrawnRows& GetMainKeys() {
        static const DrawnRows s_Rows = {
            { { KeyCode::Escape, 1.5f }, { KeyCode::F6 }, { KeyCode::F7 }, { KeyCode::F8 }, { KeyCode::F9 }, { KeyCode::F10 }, { KeyCode::F11 }, { KeyCode::F12 } },
            { { KeyCode::GraveAccent }, { KeyCode::D1 }, { KeyCode::D2 }, { KeyCode::D3 }, { KeyCode::D4 }, { KeyCode::D5 }, { KeyCode::D6 }, { KeyCode::D7 }, { KeyCode::D8 }, { KeyCode::D9 }, { KeyCode::D0 }, { KeyCode::Minus }, { KeyCode::Equal }, { KeyCode::Backspace, 2.0f } },
            { { KeyCode::Tab, 1.5f }, { KeyCode::Q }, { KeyCode::W }, { KeyCode::E }, { KeyCode::R }, { KeyCode::T }, { KeyCode::Y }, { KeyCode::U }, { KeyCode::I }, { KeyCode::O }, { KeyCode::P }, { KeyCode::LeftBracket }, { KeyCode::RightBracket }, { KeyCode::Backslash, 1.5f } },
            { { KeyCode::CapsLock, 1.8f }, { KeyCode::A }, { KeyCode::S }, { KeyCode::D }, { KeyCode::F }, { KeyCode::G }, { KeyCode::H }, { KeyCode::J }, { KeyCode::K }, { KeyCode::L }, { KeyCode::Semicolon }, { KeyCode::Apostrophe }, { KeyCode::Enter, 2.2f } },
            { { KeyCode::LeftShift, 2.3f }, { KeyCode::Z }, { KeyCode::X }, { KeyCode::C }, { KeyCode::V }, { KeyCode::B }, { KeyCode::N }, { KeyCode::M }, { KeyCode::Comma }, { KeyCode::Period }, { KeyCode::Slash }, { KeyCode::RightShift, 2.7f } },
            { { KeyCode::LeftControl, 1.9f }, { KeyCode::LeftSuper, 1.7f }, { KeyCode::Alt, 1.4f }, { KeyCode::Space, 6.2f }, { KeyCode::RightSuper, 1.7f }, { KeyCode::RightControl, 1.9f } }
        };

        return s_Rows;
    }

    static const DrawnRows& GetMiddleKeys() {
        static const DrawnRows s_Rows = {
            { { KeyCode::PrintScreen }, { KeyCode::ScrollLock }, { KeyCode::Pause } },
            { { KeyCode::Insert }, { KeyCode::Home }, { KeyCode::PageUp } },
            { { KeyCode::Delete }, { KeyCode::End }, { KeyCode::PageDown } },
            { { KeyCode::Up, 3.0f } },
            { { KeyCode::Left, 1.5f }, { KeyCode::Right, 1.5f } },
            { { KeyCode::Down, 3.0f } }
        };

        return s_Rows;
    }

    static const DrawnRows& GetNumberKeys() {
        static const DrawnRows s_Rows = {
            { { KeyCode::NumLock }, { KeyCode::KPDivide }, { KeyCode::KPMultiply }, { KeyCode::KPSubtract } },
            { { KeyCode::KP7 }, { KeyCode::KP8 }, { KeyCode::KP9 }, { KeyCode::KPAdd } },
            { { KeyCode::KP4 }, { KeyCode::KP5 }, { KeyCode::KP6 } },
            { { KeyCode::KP1 }, { KeyCode::KP2 }, { KeyCode::KP3 }, { KeyCode::KPEnter } },
            { { KeyCode::KP0, 2.0f }, { KeyCode::KPDecimal } }
        };

        return s_Rows;
    }

    static void AddKeys(Widget& parent, const Ref<InputWatch>& watch, const DrawnRows& rows) {
        static constexpr float KeySize = 64.0f;
        static constexpr float KeyGap = 6.0f;

        Column& column = parent.Add<Column>();
        column.Gap = KeyGap;
        for (const std::vector<DrawnKey>& keys : rows) {
            Row& row = column.Add<Row>();
            row.Gap = KeyGap;
            for (const DrawnKey& key : keys)
                AddInputBox(row, watch, key.Key, { key.Width * (KeySize + KeyGap) - KeyGap, KeySize }, Text(InputPrompts::GetText(key.Key)));
        }
    }

    // Keys the engine knows and no keyboard here is drawn with, without those of the marks
    static DrawnRows ListOtherKeys() {
        std::set<KeyCode> drawn = { KeyCode::F1, KeyCode::F2, KeyCode::F3, KeyCode::F4, KeyCode::F5 };
        for (const DrawnRows* rows : { &GetMainKeys(), &GetMiddleKeys(), &GetNumberKeys() }) {
            for (const std::vector<DrawnKey>& row : *rows) {
                for (const DrawnKey& key : row)
                    drawn.insert(key.Key);
            }
        }

        DrawnRows others(1);
        for (const auto& [key, name] : InputCode::GetKeyNames()) {
            if (!drawn.contains(key))
                others.front().push_back({ key });
        }

        return others;
    }

    static std::vector<InputCode> ListMouseInputs() {
        std::vector<InputCode> inputs;
        for (const auto& [button, name] : InputCode::GetMouseNames()) {
            if (ActionInput(button).Fits(ActionKind::Button))
                inputs.push_back(button);
        }

        return inputs;
    }

    static std::vector<InputCode> ListKeyboardInputs() {
        const DrawnRows others = ListOtherKeys();
        std::vector<InputCode> inputs = ListMouseInputs();
        for (const DrawnRows* rows : { &GetMainKeys(), &GetMiddleKeys(), &GetNumberKeys(), &others }) {
            for (const std::vector<DrawnKey>& row : *rows) {
                for (const DrawnKey& key : row)
                    inputs.push_back(key.Key);
            }
        }

        return inputs;
    }

    static std::vector<Ref<ActionSet>> MakeKeyboardSets() {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        AddWatchingActions(*set, ListKeyboardInputs());

        return { GetFunctionMarks(), set };
    }

    static void BuildKeyboard(StationPage& page, Panel& area) {
        const Ref<InputWatch> watch = CreateRef<InputWatch>(ListKeyboardInputs());

        Column& column = AddMiddleColumn(area);
        Row& keyboard = column.Add<Row>();
        keyboard.Gap = 24.0f;
        AddKeys(keyboard, watch, GetMainKeys());
        AddKeys(keyboard, watch, GetMiddleKeys());
        AddKeys(keyboard, watch, GetNumberKeys());
        AddKeys(column, watch, ListOtherKeys());

        Row& mouse = AddControlRow(column);
        for (const InputCode& input : ListMouseInputs())
            AddInputBox(mouse, watch, input, { 160.0f, 50.0f }, Text(InputPrompts::GetText(input)));
    }

    static void ChangeInputSettings(const std::function<void(InputSettings&)>& change) {
        InputSettings settings = InputSettings::GetCurrent();
        change(settings);
        InputSettings::Use(settings);
    }

    struct SentValues {
        std::map<GamepadCode, Vec2f> Values;

        Text Describe(const std::string& name, GamepadCode stick) const {
            const auto found = Values.find(stick);
            const Vec2f sent = found == Values.end() ? Vec2f() : found->second;
            const auto describe = [](const Vec2f& value) { return DescribeNumber(value.X) + ", " + DescribeNumber(value.Y); };

            return name + ":  sent " + describe(sent) + "   the game gets " + describe(Actions::GetAxis2D(GetWatchingAction(stick)));
        }
    };

    static void AddStick(StationPage& page, Panel& pad, const Ref<InputWatch>& watch, GamepadCode stick, GamepadCode press, const Vec2f& place) {
        static constexpr float StickSize = 130.0f;
        static constexpr float KnobSize = 40.0f;

        Panel& box = AddInputBox(pad, watch, press, { StickSize, StickSize }, Text());
        box.Place = Place::Center;
        box.Offset = place;

        Panel& knob = box.Add<Panel>();
        knob.Width = knob.Height = KnobSize;
        knob.Place = Place::Center;
        knob.Back.Color = WordColor;

        page.Every(1.0f / 60.0f, [&knob, action = GetWatchingAction(stick)] {
            knob.Offset = Actions::GetAxis2D(action) * ((StickSize - KnobSize) * 0.5f);
        });
    }

    static std::string GetStrengthAction(GamepadCode trigger) {
        return "Strength of " + InputCode(trigger).GetName();
    }

    static std::vector<Ref<ActionSet>> MakeGamepadSets() {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        AddWatchingActions(*set, { GamepadButtons.begin(), GamepadButtons.end() });
        AddWatchingActions(*set, { GamepadCode::LeftStick, GamepadCode::RightStick }, ActionKind::Axis2D);
        for (const GamepadCode trigger : { GamepadCode::LeftTrigger, GamepadCode::RightTrigger })
            set->Add(Action(GetStrengthAction(trigger), ActionKind::Axis, { trigger }));

        return { GetFunctionMarks(), set };
    }

    static void BuildGamepad(StationPage& page, Panel& area) {
        const std::vector<std::pair<GamepadCode, Vec2f>> places = {
            { GamepadCode::LeftTrigger, { -480.0f, 200.0f } }, { GamepadCode::RightTrigger, { 480.0f, 200.0f } },
            { GamepadCode::LeftShoulder, { -480.0f, 130.0f } }, { GamepadCode::RightShoulder, { 480.0f, 130.0f } },
            { GamepadCode::DPadUp, { -480.0f, 50.0f } }, { GamepadCode::DPadDown, { -480.0f, -90.0f } }, { GamepadCode::DPadLeft, { -570.0f, -20.0f } }, { GamepadCode::DPadRight, { -390.0f, -20.0f } },
            { GamepadCode::North, { 480.0f, 50.0f } }, { GamepadCode::South, { 480.0f, -90.0f } }, { GamepadCode::West, { 390.0f, -20.0f } }, { GamepadCode::East, { 570.0f, -20.0f } },
            { GamepadCode::Select, { -190.0f, 110.0f } }, { GamepadCode::TouchpadPress, { 0.0f, 110.0f } }, { GamepadCode::Start, { 190.0f, 110.0f } }
        };

        const InputSettings before = InputSettings::GetCurrent();
        page.OnLeave = [before] { InputSettings::Use(before); };

        const Ref<InputWatch> watch = CreateRef<InputWatch>(std::vector<InputCode>(GamepadButtons.begin(), GamepadButtons.end()));
        const Ref<SentValues> sent = CreateRef<SentValues>();
        page.OnInput = [sent](const Event& event) {
            if (event.GetEventType() == EventType::GamepadInput) {
                const auto& input = static_cast<const GamepadInputEvent&>(event);
                sent->Values[input.GetInput()] = input.GetValue();
            }
        };

        Column& column = AddMiddleColumn(area);
        Panel& pad = column.Add<Panel>();
        pad.Width = 1340.0f;
        pad.Height = 470.0f;
        for (const auto& [button, place] : places) {
            Panel& box = AddInputBox(pad, watch, button, { 170.0f, 62.0f }, [button = InputCode(button)] { return Text("{" + button.GetName() + "}  " + InputPrompts::GetText(button)); });
            box.Place = Place::Center;
            box.Offset = place;
        }
        AddStick(page, pad, watch, GamepadCode::LeftStick, GamepadCode::LeftStickPress, { -170.0f, -100.0f });
        AddStick(page, pad, watch, GamepadCode::RightStick, GamepadCode::RightStickPress, { 170.0f, -100.0f });

        Row& sticks = AddControlRow(column);
        sticks.Gap = 60.0f;
        AddWords(sticks, [sent] { return sent->Describe("Left stick", GamepadCode::LeftStick); }, WordSize, WordColor);
        AddWords(sticks, [sent] { return sent->Describe("Right stick", GamepadCode::RightStick); }, WordSize, WordColor);

        Row& triggers = AddControlRow(column);
        for (const auto& [name, trigger] : { std::pair { "Left trigger", GamepadCode::LeftTrigger }, std::pair { "Right trigger", GamepadCode::RightTrigger } }) {
            AddWords(triggers, name, WordSize, WordColor);
            Bar& bar = triggers.Add<Bar>([action = GetStrengthAction(trigger)] { return Actions::GetAxis(action); });
            bar.Width = 260.0f;
            bar.Height = 24.0f;
            bar.Back.Color = UntriedColor;
            bar.Fill.Color = HeldColor;
        }

        const DeadZone zone = before.GetDeadZone(GamepadCode::LeftStick);
        Row& sliders = AddControlRow(column);
        AddSliderFor(sliders, "Sticks rest up to", 0.0f, 0.4f, zone.RestsUpTo, [](float amount) {
            ChangeInputSettings([&](InputSettings& settings) {
                for (const GamepadCode stick : { GamepadCode::LeftStick, GamepadCode::RightStick }) {
                    DeadZone zone = settings.GetDeadZone(stick);
                    zone.RestsUpTo = amount;
                    zone.MovesFrom = amount + 0.05f;
                    settings.DeadZones[stick] = zone;
                }
            });
        });
        AddSliderFor(sliders, "Full from", 0.5f, 1.0f, zone.FullFrom, [](float amount) {
            ChangeInputSettings([&](InputSettings& settings) {
                for (const GamepadCode stick : { GamepadCode::LeftStick, GamepadCode::RightStick }) {
                    DeadZone zone = settings.GetDeadZone(stick);
                    zone.FullFrom = amount;
                    settings.DeadZones[stick] = zone;
                }
            });
        });
        AddSliderFor(sliders, "Triggers press at", 0.15f, 0.95f, before.GetPressPoint(GamepadCode::LeftTrigger).PressedFrom, [](float amount) {
            ChangeInputSettings([&](InputSettings& settings) {
                for (const GamepadCode trigger : { GamepadCode::LeftTrigger, GamepadCode::RightTrigger })
                    settings.PressPoints[trigger] = { .PressedFrom = amount, .LetGoBelow = amount - 0.1f };
            });
        });
    }

    static void BuildPrompts(StationPage& page, Panel& area) {
        page.OnLeave = [] { InputPrompts::SetGamepadKind(std::nullopt); };

        Column& column = AddMiddleColumn(area);
        AddWords(column, "Yes  {UIAccept}      Back  {UIBack}      Next page  {UINext}", 40.0f, WordColor);
        AddWords(column, [] {
            return Text(std::string("Used last: ") + (Actions::GetDevice() == InputDevice::Gamepad ? "gamepad" : "keyboard and mouse") + "     Pictures of: " + GamepadKindNames.at(InputPrompts::GetGamepadKind()));
        }, WordSize, WordColor);

        AddChoiceFor(column, "Pictures of", { "The gamepad used last", "Xbox", "PlayStation", "Switch" }, [](size_t option) {
            static const std::array<std::optional<GamepadKind>, 4> s_Kinds = { std::nullopt, GamepadKind::Xbox, GamepadKind::PlayStation, GamepadKind::Switch };
            InputPrompts::SetGamepadKind(s_Kinds[option]);
        });

        Grid& grid = column.Add<Grid>();
        grid.Columns = 6;
        grid.Gap = UsualGap;
        std::vector<InputCode> inputs(GamepadButtons.begin(), GamepadButtons.end());
        for (const InputCode& more : std::vector<InputCode> { GamepadCode::LeftStick, GamepadCode::RightStick, GamepadCode::DPad, KeyCode::Q, KeyCode::Space, KeyCode::LeftShift, KeyCode::Up, KeyCode::KP5, MouseCode::ButtonLeft, MouseCode::Wheel })
            inputs.push_back(more);
        for (const InputCode& input : inputs)
            AddWords(grid, [input] { return Text((InputPrompts::GetPicture(input) ? "{" + input.GetName() + "}  " : "no picture:  ") + InputPrompts::GetText(input)); }, WordSize, WordColor);
    }

    // How often each moment of an action came
    struct MomentCounts {
        std::map<std::string, std::map<ActionMoment, int>> Counts;
        std::vector<Listener> Listeners;

        void Count(const std::vector<std::string>& names) {
            for (const ActionMoment moment : { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped, ActionMoment::Canceled })
                Listeners.push_back(Actions::Listen(names, moment, [this](const ActionEvent& action) { Counts[action.Name][action.Moment]++; }));
        }

        Text Describe(const std::string& name, const std::string& words) {
            std::map<ActionMoment, int>& counts = Counts[name];
            return words + ":  begun " + std::to_string(counts[ActionMoment::Started]) + "   [color=#8CF28C]counted " + std::to_string(counts[ActionMoment::Triggered]) + "[/color]   ended "
                + std::to_string(counts[ActionMoment::Stopped]) + "   given up " + std::to_string(counts[ActionMoment::Canceled]);
        }
    };

    struct WaitingAction {
        const char* Name;
        const char* Words;
        ActionWhen When;
    };

    static const std::vector<WaitingAction>& GetWaitingActions() {
        static const std::vector<WaitingAction> s_Actions = {
            { Str::TryPress, "Press", {} },
            { Str::TryHold, "Hold for half a second", ActionWhen::Hold(0.5f) },
            { Str::TryTap, "Tap, let go within 0.2 seconds", ActionWhen::Tap(0.2f) },
            { Str::TryDoubleTap, "Press twice within 0.3 seconds", ActionWhen::DoubleTap(0.3f) },
            { Str::TryRepeat, "Repeat after 0.5, then every 0.2 seconds", ActionWhen::Repeat(0.5f, 0.2f) },
            { Str::TryToggle, "On and off", ActionWhen::Toggle() }
        };

        return s_Actions;
    }

    static std::vector<Ref<ActionSet>> MakeWaitingSets() {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        for (const WaitingAction& action : GetWaitingActions())
            set->Add(Action(action.Name, { KeyCode::Space, GamepadCode::South }, action.When));

        return { AssetManager::Load<ActionSet>(Str::MarksActionSet), set };
    }

    static void BuildWaits(StationPage& page, Panel& area) {
        std::vector<std::string> names;
        for (const WaitingAction& action : GetWaitingActions())
            names.push_back(action.Name);

        const Ref<MomentCounts> counts = CreateRef<MomentCounts>();
        counts->Count(names);

        Column& column = AddMiddleColumn(area);
        AddWords(column, "Space  {Key.Space}     or     {Pad.South}", 36.0f, WordColor);
        for (const WaitingAction& action : GetWaitingActions()) {
            AddWords(column, [counts, action] { return counts->Describe(action.Name, action.Words); }, WordSize, WordColor);

            Bar& bar = column.Add<Bar>([name = std::string(action.Name)] { return Actions::GetProgress(name); });
            bar.Width = 900.0f;
            bar.Height = 14.0f;
            bar.Back.Color = UntriedColor;
            bar.Fill.Color = [name = std::string(action.Name)] { return std::optional<Vec4f>(Actions::IsHeld(name) ? HeldColor : BoxColor); };
        }
    }

    static Ref<ActionSet> MakeSetWith(const std::string& action, ActionBlocks blocks) {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add(Action(action, { KeyCode::V, GamepadCode::RightStickPress }));
        set->SetBlocks(blocks);

        return set;
    }

    struct UpperSet {
        Ref<ActionSet> Set = MakeSetWith(Str::TryUpper, ActionBlocks::SameInputs);
        bool IsOn = false;

        void Show(bool isOn) {
            if (isOn == IsOn)
                return;

            IsOn = isOn;
            if (isOn)
                Actions::Push(Set);
            else
                Actions::Pop(Set);
        }

        void SetBlocks(ActionBlocks blocks) {
            const Ref<ActionSet> next = MakeSetWith(Str::TryUpper, blocks);
            if (IsOn)
                Actions::Swap(Set, next);
            Set = next;
        }
    };

    static std::vector<Ref<ActionSet>> MakeLowerSets() {
        return { AssetManager::Load<ActionSet>(Str::MarksActionSet), MakeSetWith(Str::TryLower, ActionBlocks::SameInputs) };
    }

    static void BuildTwoSets(StationPage& page, Panel& area) {
        const Ref<UpperSet> upper = CreateRef<UpperSet>();
        page.OnLeave = [upper] { upper->Show(false); };
        upper->Show(true);

        const Ref<MomentCounts> counts = CreateRef<MomentCounts>();
        counts->Count({ Str::TryLower, Str::TryUpper });

        Column& column = AddMiddleColumn(area);
        AddWords(column, "V  {Key.V}     or     {Pad.RightStickPress}", 36.0f, WordColor);
        AddWords(column, [counts] { return counts->Describe(Str::TryUpper, "The set on top"); }, WordSize, WordColor);
        AddWords(column, [counts] { return counts->Describe(Str::TryLower, "The set below"); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddToggle(row, "Set on top", true, [upper](bool isOn) { upper->Show(isOn); });
        AddChoiceFor(row, "It keeps from the one below", { "The same keys", "Everything", "Nothing" }, [upper](size_t option) {
            static constexpr std::array<ActionBlocks, 3> Blocks = { ActionBlocks::SameInputs, ActionBlocks::Everything, ActionBlocks::Nothing };
            upper->SetBlocks(Blocks[option]);
        });
    }

    static std::string WriteAsUTF8(char32_t letter) {
        if (letter < 0x80)
            return { (char)letter };
        if (letter < 0x800)
            return { (char)(0xC0 | letter >> 6), (char)(0x80 | (letter & 0x3F)) };
        if (letter < 0x10000)
            return { (char)(0xE0 | letter >> 12), (char)(0x80 | (letter >> 6 & 0x3F)), (char)(0x80 | (letter & 0x3F)) };

        return { (char)(0xF0 | letter >> 18), (char)(0x80 | (letter >> 12 & 0x3F)), (char)(0x80 | (letter >> 6 & 0x3F)), (char)(0x80 | (letter & 0x3F)) };
    }

    static void BuildLetters(StationPage& page, Panel& area) {
        static constexpr size_t MostLetters = 60;

        const Ref<std::vector<std::string>> letters = CreateRef<std::vector<std::string>>();
        page.OnInput = [letters](const Event& event) {
            if (event.GetEventType() == EventType::KeyTyped)
                letters->push_back(WriteAsUTF8((char32_t)static_cast<const KeyTypedEvent&>(event).GetKeyCode()));
            else if (event.GetEventType() == EventType::KeyPressed && static_cast<const KeyPressedEvent&>(event).GetKeyCode() == (int)KeyCode::Backspace && !letters->empty())
                letters->pop_back();

            if (letters->size() > MostLetters)
                letters->erase(letters->begin());
        };

        Column& column = AddMiddleColumn(area);
        Label& typed = AddWords(column, [letters] {
            std::string words;
            for (const std::string& letter : *letters)
                words += letter;
            return Text(words.empty() ? "Type something" : words);
        }, 48.0f, WordColor);
        typed.RichText = false;

        AddWords(column, [] {
            std::string held;
            for (const KeyCode key : Input::GetHeldKeys())
                held += "  " + InputCode(key).GetName();
            return Text("Held now:" + (held.empty() ? "  nothing" : held));
        }, WordSize, WordColor);

        AddWords(column, "The upper row of letters is called:  {Key.Q} {Key.W} {Key.E} {Key.R} {Key.T} {Key.Y} {Key.U} {Key.I} {Key.O} {Key.P}", WordSize, WordColor);
        AddWords(column, "and the lower one:  {Key.Z} {Key.X} {Key.C} {Key.V} {Key.B} {Key.N} {Key.M}", WordSize, WordColor);
    }

    StationPart MakeInputStations() {
        return { "14. Every key and button", {
            { "Keyboard", "Every key, and every button of the mouse",
              "Press each key and each button, also several at once. On this page only F1 to F5 mark.",
              "Green while it is held, blue once it was heard. Nothing stays green. Some keyboards don't have all of them, and the system keeps a few for itself.",
              KeysAndMouse, BuildKeyboard, StationBelow::Nothing, MakeKeyboardSets },
            { "Gamepad", "Every button of the gamepad",
              "Press everything, push the sticks slowly all around, and pull the triggers slowly. Then use the sliders by mouse. On this page only F1 to F5 mark.",
              "Green while it is held, blue once it was heard. A stick that rests gives 0, a full one 1. A trigger turns green at the point of the slider.",
              Gamepad, BuildGamepad, StationBelow::Nothing, MakeGamepadSets },
            { "Prompts", "Pictures of the keys that follow the device",
              "Use a key, the mouse, then each gamepad you have. Then choose a kind.",
              "The upper line follows what you used last, at once, and shows the names of that maker. No picture is missing or belongs to another button.",
              All, BuildPrompts },
            { "Waits", "Tap, hold, press twice",
              "Press Space or the bottom button short, long, twice, and hold it. Bring another app to the front while you hold it.",
              "Only what fits is counted, once each. Only Repeat goes on while you hold. A bar never stays full after you let go.",
              All, BuildWaits, StationBelow::Nothing, MakeWaitingSets },
            { "TwoSets", "One key in two action sets",
              "Press V or the right stick with the set on top on and off, and with each choice. Switch it while you hold the key.",
              "With the set on top only that one counts, with Nothing both do. What was begun always ends or is given up.",
              All, BuildTwoSets, StationBelow::Nothing, MakeLowerSets },
            { "Letters", "Letters by the keyboard of the system",
              "Type with Shift, Caps Lock, Alt and accents. Choose another keyboard in the system. Hold Shift, go to another app, let go there and come back. Only F1 to F5 mark.",
              "The letters are those of the chosen keyboard, and Backspace takes one away. Nothing is held when you come back.",
              { TryDevice::Keys }, BuildLetters, StationBelow::Nothing, [] { return std::vector<Ref<ActionSet>> { GetFunctionMarks() }; } }
        } };
    }
}
