#pragma once

#include <vector>

#include <Core/ThaneInternal.h>

#include "Panel.h"

namespace Thane {
    class ScrollArea : public Panel {
    public:
        bool ShowsBar = true;
        float WheelStep = 60.0f;
        float StickSpeed = 1200.0f;

        Fields( ShowsBar, WheelStep, StickSpeed );

    THANE_INTERNAL:
        struct SeenPart {
            float Start = 0.0f;
            float Length = 1.0f;
        };

        bool ScrollBy(const Vec2f& uiPixels);
        bool ScrollByWheel(const Vec2f& wheel);
        bool ScrollByStick(const Vec2f& stick, float seconds);
        bool ScrollByKeys(const Vec2f& way);
        bool WasScrolledByKeys() const { return m_ScrolledBy == ScrolledBy::Keys; }

        bool MoveBy(const Vec2f& uiPixels);
        Vec2f ScrollTo(const AABB2D& box);
        void ScrollToPart(int axis, float start);
        SeenPart GetSeenPart(int axis) const;
        const AABB2D& GetView() const { return m_View; }
        const Vec2f& GetScrolled() const { return m_Scrolled; }
        const Vec2f& GetScrolledWhenPlaced() const { return m_ScrolledWhenPlaced; }

        virtual bool ScrollsAlong(int axis) const = 0;
        virtual bool ScrollsForKeys() const { return true; }

        virtual bool StandsForItems() const { return false; }
        virtual Widget* FindInOrder(const Widget* after, bool isForward) { return nullptr; }
        virtual Widget* FindNearestItem(const AABB2D& box) { return nullptr; }
        virtual void AskAgain() {}

    protected:
        void UpdateParts() override;
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;
        bool HasRoomToFill(int axis) const override;

        virtual Vec2f MeasureInside(const Vec2f& view) const = 0;
        virtual void PlaceInside(const AABB2D& inside) = 0;

        std::vector<Widget*> GetInside() const;
        Vec2f GetViewSize() const { return m_View.GetSize(); }
        Vec2f MeasureWithoutEnd(const Widget& child, const Vec2f& view) const;

    private:
        enum class ScrolledBy { Others, Keys };

        struct Fit {
            Vec2f View;
            Vec2f Inside;
            Vec2f Bars;
        };

        const AABB2D* FindCut(const Widget& child) const override;
        Widget* FindBar(int axis) const;
        float GetBarWidth(int axis, const Vec2f& room) const;
        Fit FindFit(const Vec2f& room) const;
        void PlaceBars(const Fit& fit, const AABB2D& box);

        Vec2f m_Scrolled;
        Vec2f m_ScrolledWhenPlaced;
        ScrolledBy m_ScrolledBy = ScrolledBy::Others;
        Vec2f m_InsideSize;
        AABB2D m_View;
        mutable bool m_IsMeasuring = false;
    };
}
