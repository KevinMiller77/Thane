#include "FollowMove.h"

#include <Scene/Components.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_SamePlace = 0.001f;

    // Null if it can't be, and then an error says why
    Ref<EntityMove> FollowMove::Create(const Entity& entity, const Entity& target, const FollowOptions& options, const Ref<ScriptOwner>& owner) {
        if (!target.IsValid())
            LOG_ERR("[Motion] %s is given an entity to go after that isn't there, so nothing moves\n", MotionCalls::Follow);
        else if (entity.IsValid() && entity.GetScene() != target.GetScene())
            LOG_ERR("[Motion] %s can't go after %s, because it is in another scene, so nothing moves\n", MotionCalls::Follow, target.GetName().c_str());
        else if (target.IsPartOf(entity))
            LOG_ERR("[Motion] %s is to go after %s, which is itself or its own child, so it would never get there and nothing moves\n", entity.GetName().c_str(), target.GetName().c_str());
        else if (!options.Speed)
            LOG_ERR("[Motion] %s needs a Speed, so nothing moves\n", MotionCalls::Follow);
        else if (CheckStopsAt(MotionCalls::Follow, options.StopsAt) && CheckMoveTime(MotionCalls::Follow, options.Speed, std::nullopt, Ease::Linear, 1) && CheckFunctions(MotionCalls::Follow, MoveBasics::From(options)))
            return CreateRef<FollowMove>(entity, target, options, owner);

        return nullptr;
    }

    FollowMove::FollowMove(const Entity& entity, const Entity& target, const FollowOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, MoveBasics::From(options), owner), m_Target(target), m_Speed(*options.Speed), m_StopsAt(options.StopsAt) {}

    // What it has picked up meanwhile goes with it, so it would never get there.
    // What a rounding leaves isn't gone after, or one that waits would seem to walk and turn around
    std::optional<Vec3f> FollowMove::FindNextPlace(const Vec3f& place, float dt) {
        if (!m_Target.IsValid() || m_Target.IsPartOf(GetEntity()))
            return std::nullopt;

        const Vec3f target = m_Target.GetWorldTransform().Translation + GetWayInPhysics(m_Target, dt);
        const Vec3f goal = GetStop(place, target, m_StopsAt), way = goal - place;
        const float left = Vec3f::Magnitude(way), step = m_Speed * dt;
        if (left <= s_SamePlace)
            return place;

        return left <= step ? goal : place + way * Vec3f(step / left);
    }
}
