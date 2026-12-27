#pragma once

#include <Core/ThaneInternal.h>

#include "Panel.h"

namespace Thane {
    class ScrollArea : public Panel {
    THANE_INTERNAL:
        bool ScrollBy(const Vec2f& uiPixels);

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;
        bool HasRoomToFill(int axis) const override;

        virtual bool ScrollsAlong(int axis) const = 0;
        virtual Vec2f MeasureInside(const Vec2f& view) const = 0;
        virtual void PlaceInside(const AABB2D& inside) = 0;

        Vec2f GetViewSize() const { return m_View.GetSize(); }
        Vec2f MeasureWithoutEnd(const Widget& child, const Vec2f& view) const;

    private:
        const AABB2D* FindCut(const Widget& child) const override { return &m_View; }

        Vec2f m_Scrolled;
        Vec2f m_InsideSize;
        AABB2D m_View;
        mutable bool m_IsMeasuring = false;
    };
}
