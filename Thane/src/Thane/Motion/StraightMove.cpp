#include "StraightMove.h"

#include <algorithm>
#include <cmath>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_ThereGap = 0.01f;
    static constexpr float s_LongestLastStep = 1.001f;

    // Null if it can't be, and then an error says why
    Ref<EntityMove> StraightMove::Create(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner) {
        if (!std::isfinite(goal.X) || !std::isfinite(goal.Y) || !std::isfinite(goal.Z))
            LOG_ERR("[Motion] %s is given a place that isn't a number, so nothing moves\n", MotionCalls::MoveTo);
        else if (!options.Speed || !std::isfinite(*options.Speed) || *options.Speed <= 0.0f)
            LOG_ERR("[Motion] %s needs a Speed above 0, so nothing moves\n", MotionCalls::MoveTo);
        else if (!std::isfinite(options.StopsAt) || options.StopsAt < 0.0f)
            LOG_ERR("[Motion] StopsAt of %s is %.2f, so nothing moves. It is a distance, 0 or more\n", MotionCalls::MoveTo, options.StopsAt);
        else if (CheckFunctions(MotionCalls::MoveTo, MoveBasics::From(options)))
            return CreateRef<StraightMove>(entity, goal, options, owner);

        return nullptr;
    }

    StraightMove::StraightMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, MoveBasics::From(options), owner), m_Goal(goal), m_Speed(*options.Speed), m_StopsAt(options.StopsAt) {}

    float StraightMove::GetDistanceLeft(const Vec3f& place) const {
        return std::max(Vec3f::Magnitude(GetWay(place, m_Goal)) - m_StopsAt, 0.0f);
    }

    // What stands there already has no way, only what a rounding or a wall beside the goal has left
    Vec3f StraightMove::GetDirection() const {
        return *m_WholeDistance > s_ThereGap ? EntityMove::GetDirection() : Vec3f();
    }

    void StraightMove::NoteStep(const Vec3f& place) {
        m_Progress = *m_WholeDistance > 0.0f ? std::clamp(1.0f - GetDistanceLeft(place) / *m_WholeDistance, 0.0f, 1.0f) : 1.0f;
    }

    void StraightMove::RunToEnd() {
        m_Progress = 1.0f;
        EntityMove::RunToEnd();
    }

    float StraightMove::GetSecondsLeft() const {
        return IsRunning() && GetEntity().IsValid() ? GetDistanceLeft(GetPlace()) / m_Speed : 0.0f;
    }

    // Straight from where it is now, so what was pushed aside doesn't go back first.
    // The last step may be a tiny bit longer, or a rounding would need a step of its own
    Vec3f StraightMove::FindNextPlace(const Vec3f& place, float dt) {
        const float left = GetDistanceLeft(place), step = m_Speed * dt;
        if (!m_WholeDistance)
            m_WholeDistance = left;

        m_IsLastStep = left <= step * s_LongestLastStep;
        if (m_IsLastStep)
            return GetGoal(place);

        return place + Vec3f::Normalize(GetWay(place, m_Goal)) * Vec3f(step);
    }

    // A wall beside the goal keeps a mover a tiny bit away from it
    bool StraightMove::IsThere(const Vec3f& place) const {
        return m_IsLastStep && GetDistanceLeft(place) <= s_ThereGap;
    }

    Vec3f StraightMove::GetGoal(const Vec3f& place) const {
        const Vec3f way = GetWay(place, m_Goal);
        const float distance = Vec3f::Magnitude(way);

        return distance > m_StopsAt ? place + way * Vec3f((distance - m_StopsAt) / distance) : place;
    }
}
