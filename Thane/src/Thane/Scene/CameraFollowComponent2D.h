#pragma once

#include <optional>

#include <Core/ThaneInternal.h>
#include <Math/AABB2D.h>
#include <Math/Math.h>

#include "Entity.h"

namespace Thane {
    class CameraFollowComponent2D {
    public:
        Entity Target;

        Vec2f DeadZone;
        float Smoothing = 0.0f;
        std::optional<AABB2D> Bounds;
        bool StaysOnMap = false;
        float JumpDistance = 0.5f;

        CameraFollowComponent2D() = default;
        CameraFollowComponent2D(Entity target) : Target(target) {}

        void JumpToTarget() { m_IsJumping = true; }

        void MoveCamera(Entity camera, const Vec2f& viewSize, float ts);

    THANE_INTERNAL:
        void Wait();

    private:
        void RememberTarget(const Vec2f& position);
        bool HasTeleported(const Vec2f& target, const Vec2f& viewSize) const;
        std::optional<AABB2D> FindBounds(Entity camera);

        bool m_IsJumping = true;
        bool m_HasReportedParent = false;
        bool m_HasReportedMap = false;

        Entity m_LastTarget;
        Vec2f m_LastTargetPosition;
    };
}
