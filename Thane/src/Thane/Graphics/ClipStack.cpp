#include "ClipStack.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    static const AABB2D s_WholeTarget = { { 0.0f, 0.0f }, { 1.0f, 1.0f } };

    static const AABB2D s_FarAway = { Vec2f(-1.0e18f), Vec2f(1.0e18f) };

    void ClipStack::Push(const AABB2D& partOfTarget) {
        m_Parts.push_back(m_Parts.empty() ? partOfTarget : m_Parts.back().GetSharedPart(partOfTarget));
    }

    bool ClipStack::Pop() {
        if (m_Parts.empty())
            return false;

        m_Parts.pop_back();
        return true;
    }

    std::optional<AABB2D> ClipStack::GetCurrent() const {
        return m_Parts.empty() ? std::nullopt : std::optional<AABB2D>(m_Parts.back());
    }

    // From 0 to 1 across the target, from its bottom left. A turned area gets the upright box around it, and one that reaches behind the camera isn't cut.
    AABB2D ClipStack::ProjectToTarget(const AABB2D& area, const Mat4f& viewProj) {
        AABB2D finite = area.GetSharedPart(s_FarAway);
        const Vec2f corners[] = { finite.Min, { finite.Max.X, finite.Min.Y }, finite.Max, { finite.Min.X, finite.Max.Y } };

        std::optional<AABB2D> part;
        for (const Vec2f& corner : corners) {
            Vec4f projected = viewProj * Vec4f(corner.X, corner.Y, 0.0f, 1.0f);
            if (projected.W <= 0.0f)
                return s_WholeTarget;

            Vec2f place = { projected.X / projected.W * 0.5f + 0.5f, projected.Y / projected.W * 0.5f + 0.5f };
            part = part ? part->GetUnion({ place, place }) : AABB2D { place, place };
        }

        return *part;
    }

    Recti ClipStack::ToPixels(const AABB2D& partOfTarget, const Vec2i& targetSize) {
        AABB2D part = s_WholeTarget.GetSharedPart(partOfTarget);
        int left = (int)std::lround(std::min(part.Min.X, 1.0f) * targetSize.X);
        int bottom = (int)std::lround(std::min(part.Min.Y, 1.0f) * targetSize.Y);
        int right = (int)std::lround(std::min(part.Max.X, 1.0f) * targetSize.X);
        int top = (int)std::lround(std::min(part.Max.Y, 1.0f) * targetSize.Y);

        return { left, bottom, right - left, top - bottom };
    }
}
