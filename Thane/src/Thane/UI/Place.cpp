#include "Place.h"

namespace Thane {
    AABB2D PlaceInBox(const AABB2D& box, const Vec2f& size, Place place) {
        const int column = (int)place % 3;
        const int rowFromBottom = 2 - (int)place / 3;

        const Vec2f left = box.Max - box.Min - size;
        const Vec2f corner = box.Min + left * Vec2f((float)column, (float)rowFromBottom) * 0.5f;

        return { corner, corner + size };
    }
}
