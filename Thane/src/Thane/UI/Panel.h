#pragma once

#include "Widget.h"

namespace Thane {
    class Panel : public Widget {
    public:
        Vec2f Padding;

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;

        Vec2f GetRoomInside(const Vec2f& room) const;
        AABB2D GetBoxInside(const AABB2D& box) const;
    };
}
