#include "SeenArea2D.h"

#include <cmath>

namespace Thane {
    static constexpr float s_WithMargin = 3.0f;

    static float Project(const Vec4f& row, const Vec3f& direction) {
        return row.X * direction.X + row.Y * direction.Y + row.Z * direction.Z;
    }

    // With perspective both rows stay empty. Then everything lies in the middle of the picture, so nothing is left out.
    // The matrix of a turned or scaled camera is inverted, so its last number is only nearly 1
    SeenArea2D::SeenArea2D(const Mat4f& viewProj) {
        const Vec4f& depth = viewProj[3];
        const bool hasPerspective = depth.X != 0.0f || depth.Y != 0.0f || depth.Z != 0.0f || depth.W <= 0.0f;
        if (hasPerspective)
            return;

        const auto getDivided = [&](const Vec4f& row) { return Vec4f(row.X / depth.W, row.Y / depth.W, row.Z / depth.W, row.W / depth.W); };
        m_Across = getDivided(viewProj[0]);
        m_Upward = getDivided(viewProj[1]);
    }

    // The box counts with a margin as large as itself on each side, because the shader of a game can move or enlarge what it draws
    bool SeenArea2D::CanSee(const Vec3f& center, const Vec3f& halfRight, const Vec3f& halfUp) const {
        const auto isOutside = [&](const Vec4f& row) {
            const float reach = std::abs(Project(row, halfRight)) + std::abs(Project(row, halfUp));
            return std::abs(Project(row, center) + row.W) > 1.0f + reach * s_WithMargin;
        };

        return !isOutside(m_Across) && !isOutside(m_Upward);
    }

    // How many steps to the right and up from the origin the picture begins and ends, however the steps are turned. Nothing if that can't be said
    std::optional<AABB2D> SeenArea2D::CountIn(const Vec3f& origin, const Vec3f& right, const Vec3f& up) const {
        const Vec2f start(Project(m_Across, origin) + m_Across.W, Project(m_Upward, origin) + m_Upward.W);
        const Vec2f stepRight(Project(m_Across, right), Project(m_Upward, right));
        const Vec2f stepUp(Project(m_Across, up), Project(m_Upward, up));
        const float size = Vec2f::Cross(stepRight, stepUp);

        const auto count = [&](const Vec2f& corner) {
            const Vec2f way = corner - start;
            const Vec2f steps(Vec2f::Cross(way, stepUp) / size, Vec2f::Cross(stepRight, way) / size);
            return AABB2D { steps, steps };
        };

        const AABB2D seen = count({ -1.0f, -1.0f }).GetUnion(count({ 1.0f, -1.0f })).GetUnion(count({ 1.0f, 1.0f })).GetUnion(count({ -1.0f, 1.0f }));
        if (!std::isfinite(seen.Min.X) || !std::isfinite(seen.Min.Y) || !std::isfinite(seen.Max.X) || !std::isfinite(seen.Max.Y))
            return std::nullopt;

        return seen;
    }
}
