#pragma once

#include "ScrollArea.h"

namespace Thane {
    enum class ScrollDirection { Vertical, Horizontal, Both };

    class Scroll : public ScrollArea {
    public:
        ScrollDirection Direction = ScrollDirection::Vertical;

        Fields( Direction, ShowsBar, WheelStep, StickSpeed );

    protected:
        bool ScrollsAlong(int axis) const override;
        Vec2f MeasureInside(const Vec2f& view) const override;
        void PlaceInside(const AABB2D& inside) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Scroll>(); }
    };
}
