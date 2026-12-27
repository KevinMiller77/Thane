#pragma once

#include <vector>

#include "Panel.h"

namespace Thane {
    enum class Align { Start, Center, End };
    enum class Spread { Start, Center, End, Between, Evenly };

    class RowOrColumn : public Panel {
    public:
        float Gap = 0.0f;
        Thane::Align Align = Thane::Align::Start;
        Thane::Spread Spread = Thane::Spread::Start;

    protected:
        explicit RowOrColumn(int direction) : m_Along(direction), m_Across(direction == X ? Y : X) {}

        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;

    private:
        std::vector<Vec2f> FindSizes(const std::vector<Widget*>& children, const Vec2f& room) const;
        float AddLengths(const std::vector<Vec2f>& sizes) const;
        float GetGaps(size_t count) const { return count > 1 ? Gap * (float)(count - 1) : 0.0f; }

        const int m_Along;
        const int m_Across;

        friend class Space;
    };
}
