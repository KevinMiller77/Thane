#pragma once

#include "Widget.h"

namespace Thane {
    enum class BarStart { Left, Right, Bottom, Top };

    class Bar : public Widget {
    public:
        Live<float> Value;
        BarStart Start = BarStart::Left;

        LivePaint Fill;
        bool CropsEmptySpace = false;

        Bar(const Live<float>& value = 0.0f) : Value(value) {}

        Fields( Value, Start, Fill, CropsEmptySpace );

    protected:
        void OnDraw(const AABB2D& box) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Bar>(); }

        AABB2D FindFilledPart(const AABB2D& box) const;
    };
}
