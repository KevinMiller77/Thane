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
        float KeyStep = 0.05f;

        OwnedFunction<void(float)> OnChange;
        OwnedFunction<void()> OnRelease;

        Slider(const Live<Thane::Text>& text = {});

        Fields( Text, Value, Min, Max, Step, KeyStep );

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void UpdateParts() override;
        bool OnDrag(const Vec2f& place) override;
        void OnDragEnd() override;
        bool OnMove(Side side) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Slider>(); }

    private:
        bool ChangesSideways() const override { return true; }
        float FindFilledPart(float value) const;
        float FindValue(float part) const;
        void ChangeByHand(float value);

        struct Grab {
            float KnobFromMouse = 0.0f;
            std::optional<float> StillAt;
        };

        std::optional<Grab> m_Grab;
        std::optional<float> m_ValueByHand;
    };
}
