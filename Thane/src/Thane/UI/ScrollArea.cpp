#include "ScrollArea.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Thane {
    // While it measures there is no end in its direction, and nothing to fill. Once that is known, there is
    bool ScrollArea::HasRoomToFill(int axis) const {
        return Panel::HasRoomToFill(axis) && !(m_IsMeasuring && ScrollsAlong(axis));
    }

    // One that wants to fill is at least as long as the part that is seen
    Vec2f ScrollArea::MeasureWithoutEnd(const Widget& child, const Vec2f& view) const {
        Vec2f room = view;
        for (int axis : { X, Y }) {
            if (ScrollsAlong(axis))
                room[axis] = std::numeric_limits<float>::infinity();
        }

        m_IsMeasuring = true;
        Vec2f size = MeasureChild(child, room);
        m_IsMeasuring = false;

        for (int axis : { X, Y }) {
            const bool fills = GetUsableSize(child, axis).Kind == SizeKind::Fill;
            if (ScrollsAlong(axis) && (fills || !std::isfinite(size[axis])))
                size[axis] = std::max(std::isfinite(size[axis]) ? size[axis] : 0.0f, view[axis]);
        }

        return size;
    }

    // In its direction never more than there is room for, or it would stick out and not scroll
    Vec2f ScrollArea::GetContentSize(const Vec2f& room) const {
        Vec2f content = MeasureInside(room);
        for (int axis : { X, Y }) {
            if (ScrollsAlong(axis))
                content[axis] = std::min(content[axis], room[axis]);
        }

        return content;
    }

    // Right and down count up, from the top left. By whole real pixels, or the lines of a list would come closer and go apart while it moves
    void ScrollArea::PlaceChildren(const AABB2D& box) {
        m_View = box;
        m_InsideSize = MeasureInside(box.GetSize());
        ScrollBy({});

        const Vec2f moved = MoveToRealPixels({ {}, m_Scrolled }).Max;
        const Vec2f topLeft = { m_View.Min.X - moved.X, m_View.Max.Y + moved.Y };
        PlaceInside({ { topLeft.X, topLeft.Y - m_InsideSize.Y }, { topLeft.X + m_InsideSize.X, topLeft.Y } });
    }

    // True if there was more to see that way
    bool ScrollArea::ScrollBy(const Vec2f& uiPixels) {
        const Vec2f before = m_Scrolled, view = m_View.GetSize();
        for (int axis : { X, Y }) {
            const float most = ScrollsAlong(axis) ? std::max(m_InsideSize[axis] - view[axis], 0.0f) : 0.0f;
            m_Scrolled[axis] = std::clamp(m_Scrolled[axis] + uiPixels[axis], 0.0f, most);
        }

        return m_Scrolled != before;
    }
}
