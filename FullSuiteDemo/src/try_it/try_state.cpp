#include <try_it/try_state.h>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( MarksActionSet );

    static constexpr char MarksHelp[] = "[color=#8CF28C]They all worked[/color]  Start, 1          Only this one worked  top button, 2          [color=#FF6666]Broken[/color]  left button, 3          Skip  right trigger, 4          All pages  left trigger, 5";

    static constexpr int StripLayer = 100;
    static constexpr float StripTextSize = 22.0f;

    static const Vec4f Backdrop = { 0.05f, 0.07f, 0.11f, 1.0f };
    static const Vec4f StripColor = { 0.0f, 0.0f, 0.0f, 1.0f };
    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };

    TryState::TryState(const std::string& name) : AppState(name) {
        ActionSets = { AssetManager::Load<ActionSet>(Str::MarksActionSet) };
    }

    void TryState::OnAttach() {
        BuildScreens();
        AddStrip();
    }

    void TryState::OnDraw(const Vec2f& screenSize) {
        if (HidesBelow)
            Renderer2D::DrawQuad(screenSize * 0.5f, { screenSize.X, screenSize.Y, 1.0f }, Vec3f(), Backdrop);
    }

    bool TryState::IsOnTop() const {
        const std::vector<Ref<AppState>>& states = AppStates::GetFromBottom();
        return !states.empty() && states.back().get() == this;
    }

    void TryState::AddStrip() {
        Screen& screen = AddScreen("Strip");
        screen.TakesFocus = false;
        screen.Layer = StripLayer;
        screen.UsesAppTime = true;

        Column& strip = screen.Add<Column>();
        strip.IsShown = [this] { return IsOnTop(); };
        strip.Place = Place::BottomLeft;
        strip.Offset = { 0.0f, m_StripHeight };
        strip.Width = Size::Fill();
        strip.Padding = Vec2f(24.0f, 8.0f);
        strip.Gap = 4.0f;
        strip.Back.Color = StripColor;

        Row& facts = strip.Add<Row>();
        facts.Width = Size::Fill();
        facts.Gap = 24.0f;
        for (const auto write : { &TryIt::DescribeDevice, &TryIt::DescribeInputNow, &TryIt::DescribeSeen, &TryIt::DescribeSpeed }) {
            Label& fact = AddWords(facts, [write] { return Text(write()); }, StripTextSize, White);
            fact.Width = Size::Fill();
            fact.MaxLines = 1;
            fact.Overflow = TextOverflow::Dots;
        }

        AddWords(strip, MarksHelp, StripTextSize, Yellow);
    }

    Label& AddWords(Widget& parent, const Live<Text>& words, float size, const Vec4f& color) {
        Label& label = parent.Add<Label>(words);
        label.Size = size;
        label.Color = color;
        label.RichText = true;

        return label;
    }

    // Counts its presses in its text, so one too many can be seen
    Button& AddButton(Widget& parent, const std::string& name, const std::function<void()>& onClick) {
        const Ref<int> presses = CreateRef<int>(0);
        Button& button = parent.Add<Button>([name, presses] { return Text(*presses > 0 ? name + "  " + std::to_string(*presses) : name); });
        button.OnClick = [name, presses, onClick] {
            ++*presses;
            TryIt::Saw(name + " pressed, " + std::to_string(*presses));
            if (onClick)
                onClick();
        };

        return button;
    }
}
