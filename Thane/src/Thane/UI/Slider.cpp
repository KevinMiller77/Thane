#include "Slider.h"

#include <algorithm>
#include <cmath>

#include "Bar.h"
#include "Screen.h"

namespace Thane {
    static constexpr float s_NearlyAStep = 0.001f;
    static constexpr float s_SamePlace = 0.01f;

    namespace {
        class SliderKnob : public Widget {};

        class SliderBar : public Bar {
        public:
            SliderBar() { Add<SliderKnob>(); }

            float FindPartAt(float x) const {
                const float left = GetBox().Min.X + GetPadding().X, width = GetBox().GetSize().X - GetPadding().X * 2.0f;
                return width > 0.0f ? std::clamp((x - left) / width, 0.0f, 1.0f) : 0.0f;
            }

            std::optional<float> FindKnobFrom(float x) const {
                for (const Widget* knob : GetShownChildren()) {
                    const AABB2D& box = knob->GetBox();
                    if (x >= box.Min.X && x < box.Max.X)
                        return (box.Min.X + box.Max.X) * 0.5f - x;
                }

                return std::nullopt;
            }

            bool IsAt(float x) const { return x >= GetBox().Min.X && x < GetBox().Max.X; }

            float FindKnobHeight() const {
                const Vec2f knob = Widget::GetContentSize({});
                return knob.Y;
            }

        protected:
            Vec2f GetContentSize(const Vec2f&) const override { return {}; }

            void PlaceChildren(const AABB2D& box) override {
                const Vec2f middle = { box.Min.X + box.GetSize().X * Value.Get(), (box.Min.Y + box.Max.Y) * 0.5f };
                for (Widget* knob : GetShownChildren()) {
                    const Vec2f half = MeasureChild(*knob, box.GetSize()) * 0.5f;
                    PlaceChild(*knob, { middle - half, middle + half });
                }
            }
        };
    }

    Slider::Slider(const Live<Thane::Text>& text) : RowWithText(text) {
        Spread = Thane::Spread::Between;
        Add<SliderBar>();
    }

    // From 0 to 1. Without a range, and for a value that is no number, it is empty
    float Slider::FindFilledPart(float value) const {
        const float part = (value - Min) / (Max - Min);
        return std::isfinite(part) ? std::clamp(part, 0.0f, 1.0f) : 0.0f;
    }

    // The end can always be reached, also when the last step is a shorter one
    float Slider::FindValue(float part) const {
        const float exact = Min + (Max - Min) * part;
        if (!(Step > 0.0f) || Max == Min)
            return exact;

        const float step = Max > Min ? Step : -Step;
        const float stepped = Min + std::round((exact - Min) / step) * step;
        const bool isPastEnd = Max > Min ? stepped > Max : stepped < Max;
        const bool isEndCloser = std::abs(Max - exact) < std::abs(stepped - exact);

        return isPastEnd || isEndCloser ? Max : stepped;
    }

    // The knob may be higher than the bar and the words, and can be grabbed there too
    Vec2f Slider::GetContentSize(const Vec2f& room) const {
        const Vec2f content = RowWithText::GetContentSize(room);
        const SliderBar* bar = FindPart<SliderBar>();

        return { content.X, std::max(content.Y, bar ? bar->FindKnobHeight() : 0.0f) };
    }

    // While it is dragged or a key is held, the player's hand counts and not the function. A value that the game has set itself stays
    void Slider::UpdateParts() {
        RowWithText::UpdateParts();
        if (m_ValueByHand && Value.HasFunction())
            Value.Change(*m_ValueByHand);

        if (SliderBar* bar = FindPart<SliderBar>())
            bar->Value = FindFilledPart(Value.Get());
    }

    void Slider::ChangeByHand(float value) {
        if (!std::isfinite(value) || value == m_ValueByHand || !Value.CanChange())
            return;

        m_ValueByHand = value;
        Value.Change(value);
        OnChange(value);
    }

    // Whoever grabs the knob beside its middle keeps it there. A press on the bar brings it. After that, nothing changes before the mouse moves on the screen, which itself moves on while it opens
    bool Slider::OnDrag(const Vec2f& place) {
        const SliderBar* bar = FindPart<SliderBar>();
        if (!bar || !Value.CanChange())
            return m_Grab.has_value();

        const float onScreen = place.X - m_Screen->GetBox().Min.X;
        if (!m_Grab) {
            const std::optional<float> fromMouse = bar->FindKnobFrom(place.X);
            if (!fromMouse && !bar->IsAt(place.X))
                return false;

            m_Grab = { fromMouse.value_or(0.0f), fromMouse ? std::optional(onScreen) : std::nullopt };
            m_ValueByHand = Value.Get();
        }

        if (m_Grab->StillAt && std::abs(*m_Grab->StillAt - onScreen) < s_SamePlace)
            return true;

        m_Grab->StillAt = onScreen;
        ChangeByHand(FindValue(bar->FindPartAt(place.X + m_Grab->KnobFromMouse)));

        return true;
    }

    // Counted from Min, so from between two steps it goes to one of them
    bool Slider::OnMove(Side side) {
        const float range = Max - Min;
        const float step = Step > 0.0f ? std::copysign(Step, range) : range * KeyStep;
        if (side == Side::Top || side == Side::Bottom || range == 0.0f || step == 0.0f)
            return false;

        if (!m_ValueByHand)
            m_ValueByHand = Value.Get();

        const float steps = FindFilledPart(Value.Get()) * range / step;
        const float next = side == Side::Right ? std::floor(steps + s_NearlyAStep) + 1.0f : std::ceil(steps - s_NearlyAStep) - 1.0f;
        ChangeByHand(std::clamp(Min + next * step, std::min(Min, Max), std::max(Min, Max)));

        return true;
    }

    void Slider::OnDragEnd() {
        m_Grab.reset();
        m_ValueByHand.reset();
        OnRelease();
    }
}
