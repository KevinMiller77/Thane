#pragma once

#include <optional>

#include <Math/AABB2D.h>
#include <Math/Math.h>

namespace Thane {
    class SeenArea2D {
    public:
        SeenArea2D() = default;
        explicit SeenArea2D(const Mat4f& viewProj);

        bool CanSee(const Vec3f& center, const Vec3f& halfRight, const Vec3f& halfUp) const;

        std::optional<AABB2D> CountIn(const Vec3f& origin, const Vec3f& right, const Vec3f& up) const;

    private:
        Vec4f m_Across { 0.0f, 0.0f, 0.0f, 0.0f };
        Vec4f m_Upward { 0.0f, 0.0f, 0.0f, 0.0f };
    };
}
