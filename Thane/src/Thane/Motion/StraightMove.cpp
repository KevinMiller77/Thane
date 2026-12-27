#include "StraightMove.h"

#include <algorithm>
#include <cmath>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_LongestLastStep = 1.001f;

    // Null if it can't be, and then an error says why
    Ref<EntityMove> StraightMove::Create(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner) {
        if (!std::isfinite(goal.X) || !std::isfinite(goal.Y) || !std::isfinite(goal.Z))
            LOG_ERR("[Motion] %s is given a place that isn't a number, so nothing moves\n", MotionCalls::MoveTo);
        else if (!options.Speed || !std::isfinite(*options.Speed) || *options.Speed <= 0.0f)
            LOG_ERR("[Motion] %s needs a Speed above 0, so nothing moves\n", MotionCalls::MoveTo);
        else if (options.OnDone && !OwnedFunction<void()>(options.OnDone))
            LOG_ERR("[Motion] OnDone of %s can't be called, because the script that gives it is gone, so nothing moves. Let a script that stays give it\n", MotionCalls::MoveTo);
        else
            return CreateRef<StraightMove>(entity, goal, options, owner);

        return nullptr;
    }

    StraightMove::StraightMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, options.OnDone, owner), m_Goal(goal), m_Speed(*options.Speed) {}

    float StraightMove::GetDistanceLeft(const Vec3f& place) const {
        return Vec3f::Magnitude(m_Goal - place);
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

    // The last step may be a tiny bit longer, or a rounding would need a step of its own
    Vec3f StraightMove::FindNextPlace(const Vec3f& place, float dt) {
        const float left = GetDistanceLeft(place), step = m_Speed * dt;
        if (!m_WholeDistance)
            m_WholeDistance = left;

        m_IsLastStep = left <= step * s_LongestLastStep;
        if (m_IsLastStep)
            return GetGoal(place);

        return place + Vec3f::Normalize(m_Goal - place) * Vec3f(step);
    }

    bool StraightMove::IsThere(const Vec3f& place) const {
        return m_IsLastStep;
    }
}
