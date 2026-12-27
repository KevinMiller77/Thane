#include "Choice.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

#include "Button.h"
#include "Label.h"

namespace Thane {
    static constexpr char s_LeftArrow[]  = "ChoiceArrow.Left";
    static constexpr char s_RightArrow[] = "ChoiceArrow.Right";

    namespace {
        class ChoiceParts : public Row {
        public:
            using Row::GetChildren;

        protected:
            std::string_view GetEngineTypeName() const override { return {}; }
        };

        class ChoiceButton : public Button {
        public:
            using Button::Button;
            using Button::PlayLookSound;
        };

        class ChoiceArrow : public ChoiceButton {
        public:
            ChoiceArrow(const std::string& sign, std::function<bool()> canPress, std::function<void()> whenPressed)
                : ChoiceButton(sign),m_CanPress(std::move(canPress)), m_WhenPressed(std::move(whenPressed)) {}

        protected:
            void OnPress() override { m_WhenPressed(); }
            void OnUpdate(float seconds) override { IsEnabled = m_CanPress(); }

            // The sprite in Fill is the arrow, because the one in Back may be that of all buttons. It is as big as it is drawn, unless its look says how big
            Vec2f GetContentSize(const Vec2f& room) const override {
                const Paint& arrow = GetLook().Fill;
                if (!arrow.Sprite.Get())
                    return Button::GetContentSize(room);

                return GetLook().Size ? Vec2f() : arrow.Sprite.Get()->GetSizeInPixels() * arrow.PixelSize.value_or(1.0f);
            }

            // Without a place the sign isn't seen
            void PlaceChildren(const AABB2D& box) override {
                if (!GetLook().Fill.Sprite.Get())
                    Button::PlaceChildren(box);
            }

            void OnDraw(const AABB2D& box) override { DrawPaint(GetLook().Fill, box); }

        private:
            std::function<bool()> m_CanPress;
            std::function<void()> m_WhenPressed;
        };

        class ChoiceTab : public ChoiceButton {
        public:
            ChoiceTab(const Thane::Text& text, std::function<bool()> isChosen, std::function<void()> whenPressed)
                : ChoiceButton(text),m_IsChosen(std::move(isChosen)), m_WhenPressed(std::move(whenPressed)) {}

        protected:
            void OnPress() override { m_WhenPressed(); }
            bool IsChosen() const override { return m_IsChosen(); }

        private:
            std::function<bool()> m_IsChosen;
            std::function<void()> m_WhenPressed;
        };

        class ChoiceValue : public Panel {
        public:
            // All options are in it and only one is seen, so it is as wide as the longest and nothing beside it moves
            ChoiceValue(const std::vector<Thane::Text>& options, std::function<size_t()> getChosen) : m_GetChosen(std::move(getChosen)) {
                for (const Thane::Text& option : options)
                    Add<Label>(option).Place = Thane::Place::Center;
            }

        protected:
            void OnUpdate(float seconds) override {
                const std::vector<Widget*> labels = GetChildren();
                for (size_t i = 0; i < labels.size(); i++)
                    labels[i]->Opacity = i == m_GetChosen() ? 1.0f : 0.0f;
            }

            std::string_view GetEngineTypeName() const override { return {}; }

        private:
            std::function<size_t()> m_GetChosen;
        };
    }

    Choice::Choice(const Live<Thane::Text>& text) : RowWithText(text) {
        Spread = Thane::Spread::Between;
        Add<ChoiceParts>();
    }

    // The last one, if the value is past it
    size_t Choice::GetChosen() const {
        return Options.empty() ? 0 : std::min(Value.Get(), Options.size() - 1);
    }

    void Choice::Choose(size_t option) {
        if (option == GetChosen() || option >= Options.size() || !Value.CanChange())
            return;

        Value.Change(option);
        OnChange(option);
    }

    // Also at its ends, or one press too many would leave it
    bool Choice::OnMove(Side side) {
        const bool isSideways = side == Side::Left || side == Side::Right;
        if (!isSideways || Options.empty())
            return false;

        const size_t chosen = GetChosen();
        const bool isRight = side == Side::Right;
        const bool hasNext = isRight ? chosen + 1 < Options.size() : chosen > 0;
        if (hasNext && Value.CanChange()) {
            const size_t next = isRight ? chosen + 1 : chosen - 1;
            PlayPressOf(next);
            Choose(next);
        }

        return true;
    }

    // What the mouse would have pressed for this option: its tab, or the arrow that goes there
    void Choice::PlayPressOf(size_t option) const {
        const ChoiceParts* parts = FindPart<ChoiceParts>();
        const std::vector<Widget*> pressed = parts ? parts->GetChildren() : std::vector<Widget*>();
        const size_t place = m_ShowsTabs ? option : option > GetChosen() ? 2 : 0;
        if (place < pressed.size())
            static_cast<const ChoiceButton*>(pressed[place])->PlayLookSound(&Look::Pressed);
    }

    void Choice::MakeArrows(Widget& parts) {
        parts.Add<ChoiceArrow>("<", [this] { return GetChosen() > 0; }, [this] { Choose(GetChosen() - 1); }).Style = s_LeftArrow;
        parts.Add<ChoiceValue>(Options, [this] { return GetChosen(); });
        parts.Add<ChoiceArrow>(">", [this] { return GetChosen() + 1 < Options.size(); }, [this] { Choose(GetChosen() + 1); }).Style = s_RightArrow;
    }

    void Choice::MakeTabs(Widget& parts) {
        for (size_t i = 0; i < Options.size(); i++)
            parts.Add<ChoiceTab>(Options[i], [this, i] { return GetChosen() == i; }, [this, i] { Choose(i); });
    }

    // What it is made of belongs to it and can't outlive it, so these functions may use it
    void Choice::UpdateParts() {
        RowWithText::UpdateParts();
        ChoiceParts* parts = FindPart<ChoiceParts>();
        if (!parts)
            return;

        parts->Gap = Gap;
        parts->Align = Align;
        if (m_ShownOptions == Options && m_ShowsTabs == AsTabs)
            return;

        m_ShownOptions = Options;
        m_ShowsTabs = AsTabs;
        parts->Clear();
        if (AsTabs)
            MakeTabs(*parts);
        else if (!Options.empty())
            MakeArrows(*parts);
    }
}
