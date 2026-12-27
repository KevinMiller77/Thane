#include "CameraFollowComponent2D.h"

#include <algorithm>
#include <cmath>

#include <Scene/Components.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

namespace Thane {
    static float GetPastDeadZone(float distance, float deadZone) {
        return distance - std::clamp(distance, -deadZone, deadZone);
    }

    static float KeepViewInside(float middle, float viewLength, float min, float max) {
        if (max - min <= viewLength)
            return (min + max) * 0.5f;

        return std::clamp(middle, min + viewLength * 0.5f, max - viewLength * 0.5f);
    }

    static Vec2f KeepInBounds(const Vec2f& middle, const Vec2f& viewSize, const std::optional<AABB2D>& bounds) {
        if (!bounds)
            return middle;

        return { KeepViewInside(middle.X, viewSize.X, bounds->Min.X, bounds->Max.X), KeepViewInside(middle.Y, viewSize.Y, bounds->Min.Y, bounds->Max.Y) };
    }

    // Around all maps of the scene, except those on the screen overlay
    static std::optional<AABB2D> FindMapBounds(Scene& scene) {
        std::optional<AABB2D> bounds;
        for (entt::entity handle : scene.GetView<TileMapComponent>()) {
            Entity entity(handle, &scene);
            const Ref<TileMap>& map = entity.GetComponent<TileMapComponent>().Map.Get();
            if (!map || entity.GetRoot().HasComponent<ScreenOverlayComponent>())
                continue;

            AABB2D placed = entity.GetDrawnTransform().GetPlacedBounds(map->GetBounds());
            bounds = bounds ? bounds->GetUnion(placed) : placed;
        }

        return bounds;
    }

    // DeadZone is how far the target may be from the middle. Smoothing is the seconds in which half of the way is made up.
    // A target that moves further than JumpDistance in one frame was teleported. It is a part of the view: 0.5 is half of it.
    void CameraFollowComponent2D::MoveCamera(Entity camera, const Vec2f& viewSize, float ts) {
        if (!Target.IsValid())
            return;

        if (!camera.HasComponent<RootEntityComponent>()) {
            if (!m_HasReportedParent)
                LOG_ERR("[Camera] %s has a parent, so it can't follow anything\n", camera.GetName().c_str());

            m_HasReportedParent = true;
            return;
        }

        Vec3f drawn = Target.GetDrawnTransform().Translation;
        Vec3f& translation = camera.GetComponent<TransformComponent>().Translation;
        Vec2f target(drawn.X, drawn.Y), position(translation.X, translation.Y);

        bool jumps = m_IsJumping || HasTeleported(target, viewSize);
        RememberTarget(target);

        std::optional<AABB2D> bounds = FindBounds(camera);
        Vec2f goal = target;
        if (!jumps)
            goal = position + Vec2f(GetPastDeadZone(target.X - position.X, DeadZone.X), GetPastDeadZone(target.Y - position.Y, DeadZone.Y));
        goal = KeepInBounds(goal, viewSize, bounds);

        float madeUp = jumps || Smoothing <= 0.0f ? 1.0f : 1.0f - std::pow(0.5f, ts / Smoothing);
        position = KeepInBounds(position + (goal - position) * madeUp, viewSize, bounds);

        translation.X = position.X;
        translation.Y = position.Y;
    }

    // While something else moves the camera. What the target does meanwhile is no jump, so it goes on softly after it
    void CameraFollowComponent2D::Wait() {
        if (!Target.IsValid())
            return;

        const Vec3f drawn = Target.GetDrawnTransform().Translation;
        RememberTarget({ drawn.X, drawn.Y });
    }

    void CameraFollowComponent2D::RememberTarget(const Vec2f& position) {
        m_IsJumping = false;
        m_LastTarget = Target;
        m_LastTargetPosition = position;
    }

    bool CameraFollowComponent2D::HasTeleported(const Vec2f& target, const Vec2f& viewSize) const {
        if (Target != m_LastTarget || viewSize == Vec2f())
            return false;

        Vec2f moved = target - m_LastTargetPosition;
        return std::abs(moved.X) > viewSize.X * JumpDistance || std::abs(moved.Y) > viewSize.Y * JumpDistance;
    }

    std::optional<AABB2D> CameraFollowComponent2D::FindBounds(Entity camera) {
        if (Bounds || !StaysOnMap)
            return Bounds;

        std::optional<AABB2D> bounds = FindMapBounds(*camera.GetScene());
        if (!bounds && !m_HasReportedMap)
            LOG_WRN("[Camera] %s should stay on the map, but %s has none\n", camera.GetName().c_str(), camera.GetScene()->GetName().c_str());
        m_HasReportedMap = !bounds;

        return bounds;
    }
}
