#include "Slider.h"

#include <algorithm>
#include <cmath>

#include "Bar.h"

namespace Thane {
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

                const bool isOnBar = x >= GetBox().Min.X && x < GetBox().Max.X;
                return isOnBar ? std::optional(0.0f) : std::nullopt;
            }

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
        if (Step <= 0.0f || Max == Min)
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

    // While it is dragged, the player's hand counts and not the function
    void Slider::OnUpdate(float seconds) {
        RowWithText::OnUpdate(seconds);
        if (m_KnobFromMouse)
            Value.Change(m_ValueByHand);

        if (SliderBar* bar = FindPart<SliderBar>())
            bar->Value = FindFilledPart(Value.Get());
    }

    // Whoever grabs the knob beside its middle keeps it there, so a press alone changes nothing. A press on the bar brings it
    bool Slider::OnDrag(const Vec2f& place) {
        const SliderBar* bar = FindPart<SliderBar>();
        if (bar && !m_KnobFromMouse)
            m_KnobFromMouse = bar->FindKnobFrom(place.X);
        if (!bar || !m_KnobFromMouse)
            return false;

        const float before = Value.Get();
        m_ValueByHand = FindValue(bar->FindPartAt(place.X + *m_KnobFromMouse));
        Value.Change(m_ValueByHand);
        if (m_ValueByHand != before)
            OnChange(m_ValueByHand);

        return true;
    }

    void Slider::OnDragEnd() {
        m_KnobFromMouse.reset();
        OnRelease();
    }
}
