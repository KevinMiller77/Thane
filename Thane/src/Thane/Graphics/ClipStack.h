#pragma once

#include <optional>
#include <vector>

#include <Math/AABB2D.h>
#include <Math/Math.h>
#include <Math/Rect.h>

namespace Thane {
    class ClipStack {
    public:
        void Push(const AABB2D& partOfTarget);
        bool Pop();
        void Clear() { m_Parts.clear(); }

        size_t GetCount() const { return m_Parts.size(); }
        std::optional<AABB2D> GetCurrent() const;

        static AABB2D ProjectToTarget(const AABB2D& area, const Mat4f& viewProj);
        static Recti ToPixels(const AABB2D& partOfTarget, const Vec2i& targetSize);

    private:
        std::vector<AABB2D> m_Parts;
    };
}
