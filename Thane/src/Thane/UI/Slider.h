#pragma once

#include <optional>

#include "RowWithText.h"

namespace Thane {
    class Slider : public RowWithText {
    public:
        Live<float> Value = 0.0f;
        float Min = 0.0f;
        float Max = 1.0f;
        float Step = 0.0f;

        OwnedFunction<void(float)> OnChange;
        OwnedFunction<void()> OnRelease;

        Slider(const Live<Thane::Text>& text = {});

        Fields( Text, Value, Min, Max, Step );

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void OnUpdate(float seconds) override;
        bool OnDrag(const Vec2f& place) override;
        void OnDragEnd() override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Slider>(); }

    private:
        float FindFilledPart(float value) const;
        float FindValue(float part) const;

        std::optional<float> m_KnobFromMouse;
        float m_ValueByHand = 0.0f;
    };
}
