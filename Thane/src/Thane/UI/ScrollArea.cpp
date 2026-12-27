#include "ScrollArea.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace Thane {
    static constexpr float s_NearlyFits = 0.01f;

    namespace {
        class ScrollKnob : public Widget {
        protected:
            Vec2f GetContentSize(const Vec2f&) const override { return {}; }
        };

        class ScrollBar : public Widget {
        public:
            ScrollBar(ScrollArea& area, int axis) : Axis(axis), m_Area(area) { Add<ScrollKnob>(); }

            const int Axis;

        protected:
            bool CanPress() const override { return true; }
            Vec2f GetContentSize(const Vec2f&) const override { return {}; }

            // However much there is, the knob stays big enough to be grabbed
            void PlaceChildren(const AABB2D& box) override {
                const float whole = box.GetSize()[Axis];
                const ScrollArea::SeenPart seen = m_Area.GetSeenPart(Axis);
                for (Widget* knob : GetShownChildren()) {
                    const Vec2f smallest = MeasureChild(*knob, box.GetSize());
                    const float length = std::min(std::max(seen.Length * whole, std::max(smallest.X, smallest.Y)), whole);
                    const float start = seen.Start * (whole - length);

                    AABB2D place = box;
                    if (Axis == X)
                        place = { { box.Min.X + start, box.Min.Y }, { box.Min.X + start + length, box.Max.Y } };
                    else
                        place = { { box.Min.X, box.Max.Y - start - length }, { box.Max.X, box.Max.Y - start } };
                    PlaceChild(*knob, place);
                }
            }

            // As on a Slider: the knob stays where it was grabbed, and a press beside it brings its middle
            bool OnDrag(const Vec2f& place) override {
                const std::vector<Widget*> knobs = GetShownChildren();
                if (knobs.empty())
                    return true;

                const AABB2D& knob = knobs.front()->GetBox();
                const float mouse = GetFromStart(place), start = GetFromStart(Axis == X ? knob.Min : knob.Max), length = knob.GetSize()[Axis];
                if (!m_MouseOnKnob)
                    m_MouseOnKnob = mouse >= start && mouse < start + length ? mouse - start : length * 0.5f;

                const float free = GetBox().GetSize()[Axis] - GetPadding()[Axis] * 2.0f - length;
                if (free > 0.0f)
                    m_Area.ScrollToPart(Axis, (mouse - *m_MouseOnKnob) / free);

                return true;
            }

            void OnDragEnd() override { m_MouseOnKnob.reset(); }

        private:
            // From the top or from the left, as the area counts
            float GetFromStart(const Vec2f& place) const {
                return (Axis == X ? place.X - GetBox().Min.X : GetBox().Max.Y - place.Y) - GetPadding()[Axis];
            }

            ScrollArea& m_Area;
            std::optional<float> m_MouseOnKnob;
        };
    }

    // Made again when the game has cleared all that is in it
    void ScrollArea::UpdateParts() {
        for (int axis : { X, Y }) {
            if (!FindBar(axis))
                Add<ScrollBar>(*this, axis);
            FindBar(axis)->IsShown = ShowsBar && ScrollsAlong(axis);
        }
    }

    Widget* ScrollArea::FindBar(int axis) const {
        for (Widget* child : GetChildren()) {
            const ScrollBar* bar = dynamic_cast<const ScrollBar*>(child);
            if (bar && bar->Axis == axis)
                return child;
        }

        return nullptr;
    }

    std::vector<Widget*> ScrollArea::GetInside() const {
        std::vector<Widget*> inside = GetShownChildren();
        std::erase_if(inside, [](const Widget* child) { return dynamic_cast<const ScrollBar*>(child) != nullptr; });

        return inside;
    }

    const AABB2D* ScrollArea::FindCut(const Widget& child) const {
        return dynamic_cast<const ScrollBar*>(&child) ? nullptr : &m_View;
    }

    float ScrollArea::GetBarWidth(int axis, const Vec2f& room) const {
        const Widget* bar = FindBar(axis);
        return bar && bar->IsShown.Get() ? MeasureChild(*bar, room)[axis == X ? Y : X] : 0.0f;
    }

    // Each bar takes room from the other direction, so what still fitted there may need one too
    ScrollArea::Fit ScrollArea::FindFit(const Vec2f& room) const {
        Fit fit { room, MeasureInside(room) };
        for (int axis : { Y, X, Y }) {
            const int across = axis == X ? Y : X;
            const bool needsBar = fit.Bars[across] == 0.0f && fit.Inside[axis] > fit.View[axis] + s_NearlyFits;
            if (!needsBar)
                continue;

            fit.Bars[across] = GetBarWidth(axis, room);
            fit.View[across] = std::max(room[across] - fit.Bars[across], 0.0f);
            fit.Inside = MeasureInside(fit.View);
        }

        return fit;
    }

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
        const Fit fit = FindFit(room);
        Vec2f content = fit.Inside + fit.Bars;
        for (int axis : { X, Y }) {
            if (ScrollsAlong(axis))
                content[axis] = std::min(content[axis], room[axis]);
        }

        return content;
    }

    // Right and down count up, from the top left. By whole real pixels, or the lines of a list would come closer and go apart while it moves
    void ScrollArea::PlaceChildren(const AABB2D& box) {
        const Fit fit = FindFit(box.GetSize());
        m_View = PlaceInBox(box, fit.View, Thane::Place::TopLeft);
        m_InsideSize = fit.Inside;
        MoveBy({});
        PlaceBars(fit, box);

        m_ScrolledWhenPlaced = MoveToRealPixels({ {}, m_Scrolled }).Max;
        const Vec2f topLeft = { m_View.Min.X - m_ScrolledWhenPlaced.X, m_View.Max.Y + m_ScrolledWhenPlaced.Y };
        PlaceInside({ { topLeft.X, topLeft.Y - m_InsideSize.Y }, { topLeft.X + m_InsideSize.X, topLeft.Y } });
    }

    // One that isn't needed gets no place, so nobody sees it
    void ScrollArea::PlaceBars(const Fit& fit, const AABB2D& box) {
        if (fit.Bars.X > 0.0f)
            PlaceChild(*FindBar(Y), { { m_View.Max.X, m_View.Min.Y }, { box.Max.X, box.Max.Y } });
        if (fit.Bars.Y > 0.0f)
            PlaceChild(*FindBar(X), { box.Min, { m_View.Max.X, m_View.Min.Y } });
    }

    // Both from 0 to 1. At 1 the start of what is seen is as far as it can go
    ScrollArea::SeenPart ScrollArea::GetSeenPart(int axis) const {
        const float view = GetViewSize()[axis], hidden = m_InsideSize[axis] - view;
        return hidden > s_NearlyFits ? SeenPart { m_Scrolled[axis] / hidden, view / m_InsideSize[axis] } : SeenPart();
    }

    void ScrollArea::ScrollToPart(int axis, float start) {
        Vec2f wanted;
        wanted[axis] = start * (m_InsideSize[axis] - GetViewSize()[axis]) - m_Scrolled[axis];
        ScrollBy(wanted);
    }

    // Up and left are plus. A wheel that only turns up and down also moves what only goes sideways
    bool ScrollArea::ScrollByWheel(const Vec2f& wheel) {
        const bool isOnlySideways = ScrollsAlong(X) && !ScrollsAlong(Y);
        const float sideways = isOnlySideways && wheel.X == 0.0f ? wheel.Y : wheel.X;

        return ScrollBy(Vec2f(sideways, wheel.Y) * -WheelStep);
    }

    bool ScrollArea::ScrollByStick(const Vec2f& stick, float seconds) {
        return ScrollBy(Vec2f(stick.X, -stick.Y) * (StickSpeed * seconds));
    }

    // As little as needed. The box is from the last layout, and it says how far that one moves. One that is too big shows its start. What is shown now wasn't scrolled away by keys any more
    Vec2f ScrollArea::ScrollTo(const AABB2D& box) {
        m_ScrolledBy = ScrolledBy::Others;
        const Vec2f view = GetViewSize(), size = box.GetSize();
        const Vec2f start = Vec2f(box.Min.X - m_View.Min.X, m_View.Max.Y - box.Max.Y) + m_ScrolledWhenPlaced;
        Vec2f wanted = m_Scrolled;
        for (int axis : { X, Y })
            wanted[axis] = std::min(std::max(wanted[axis], start[axis] + size[axis] - view[axis]), start[axis]);
        MoveBy(wanted - m_Scrolled);

        const Vec2f moved = m_Scrolled - m_ScrolledWhenPlaced;
        return { -moved.X, moved.Y };
    }

    // For the player and the game. The next key leads back to the focus, if that went out of the view
    bool ScrollArea::ScrollBy(const Vec2f& uiPixels) {
        const bool hasMoved = MoveBy(uiPixels);
        if (hasMoved)
            m_ScrolledBy = ScrolledBy::Others;

        return hasMoved;
    }

    // Past what keys can't choose, such as a long text. The next key goes on from there
    bool ScrollArea::ScrollByKeys(const Vec2f& way) {
        const bool hasMoved = MoveBy(way * WheelStep);
        if (hasMoved)
            m_ScrolledBy = ScrolledBy::Keys;

        return hasMoved;
    }

    // True if there was more to see that way, and not only a rest that rounding has left. Who scrolled last stays, because a layout and a list that keeps its place move it too
    bool ScrollArea::MoveBy(const Vec2f& uiPixels) {
        const Vec2f before = m_Scrolled, view = m_View.GetSize();
        for (int axis : { X, Y }) {
            const float most = ScrollsAlong(axis) ? std::max(m_InsideSize[axis] - view[axis], 0.0f) : 0.0f;
            m_Scrolled[axis] = std::clamp(m_Scrolled[axis] + uiPixels[axis], 0.0f, most);
        }

        const Vec2f moved = m_Scrolled - before;
        return std::abs(moved.X) > s_NearlyFits || std::abs(moved.Y) > s_NearlyFits;
    }
}
