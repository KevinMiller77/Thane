#include "Bar.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    // Zero divided by zero is no number, and shows an empty bar. Anything above 0 shows at least one real pixel
    AABB2D Bar::FindFilledPart(const AABB2D& box) const {
        const float part = std::isnan(Value.Get()) ? 0.0f : std::clamp(Value.Get(), 0.0f, 1.0f);
        const Vec2f filled = MoveToRealPixels({ Vec2f(), box.GetSize() * part }).Max;

        AABB2D area = box;
        switch (Start) {
            case BarStart::Left:   area.Max.X = box.Min.X + filled.X; break;
            case BarStart::Right:  area.Min.X = box.Max.X - filled.X; break;
            case BarStart::Bottom: area.Max.Y = box.Min.Y + filled.Y; break;
            case BarStart::Top:    area.Min.Y = box.Max.Y - filled.Y; break;
        }

        return area;
    }

    // The whole picture with only a part of it shown, or a picture as long as the part that is full
    void Bar::OnDraw(const AABB2D& box) {
        const Paint paint = Fill.GetOver(GetLook().Fill);
        const AABB2D filled = FindFilledPart(box);

        if (CropsEmptySpace)
            DrawPaint(paint, box, filled);
        else
            DrawPaint(paint, filled);
    }
}
