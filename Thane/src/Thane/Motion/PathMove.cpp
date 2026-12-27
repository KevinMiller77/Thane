#include "PathMove.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <Utils/Logging.h>

namespace Thane {
    // Null if it can't be, and then an error says why
    Ref<EntityMove> PathMove::Create(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner) {
        if (path.GetPoints().empty())
            LOG_ERR("[Motion] %s is given a path without points, so nothing moves\n", MotionCalls::MoveAlong);
        else if (!std::isfinite(options.StartsAt))
            LOG_ERR("[Motion] StartsAt of %s isn't a number, so nothing moves. It is a distance on the path\n", MotionCalls::MoveAlong);
        else if (CheckMoveTime(MotionCalls::MoveAlong, options.Speed, options.Seconds, options.Ease, options.Times) && CheckFunctions(MotionCalls::MoveAlong, MoveBasics::From(options)))
            return CreateRef<PathMove>(entity, path, options, owner);

        return nullptr;
    }

    PathMove::PathMove(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, MoveBasics::From(options), owner), m_Path(path), m_Options(options), m_WaysLeft(options.Times) {
        m_Options.OnDone = m_Options.OnBlocked = nullptr;
        if (!path.IsClosed())
            m_Options.StartsAt = std::clamp(options.StartsAt, 0.0f, path.GetLength());
    }

    void PathMove::RunToEnd() {
        if (m_Options.Times != Forever)
            GoToLastWay();

        EntityMove::RunToEnd();
    }

    // One without an end gives that of the way it is on
    float PathMove::GetProgress() const {
        if (m_Options.Times == Forever)
            return (float)m_Part;

        return (float)((m_Options.Times - m_WaysLeft + m_Part) / m_Options.Times);
    }

    float PathMove::GetSecondsLeft() const {
        if (m_Options.Times == Forever)
            return std::numeric_limits<float>::infinity();

        return GetWaySeconds() * (float)(1.0 - m_Part) + GetSecondsFor(m_Path.GetLength()) * (float)(m_WaysLeft - 1);
    }

    // Round a closed path it always is all of it, wherever it starts
    float PathMove::GetWayLength() const {
        const bool isCut = m_IsFirstWay && !m_Path.IsClosed();
        return m_Path.GetLength() - (isCut ? m_Options.StartsAt : 0.0f);
    }

    // Beside the path. The way it is on can have no length, and then it still isn't thrown there. 0 is without a limit
    float PathMove::GetSpeed() const {
        if (m_Options.Speed)
            return *m_Options.Speed;

        return *m_Options.Seconds > 0.0f ? m_Path.GetLength() / *m_Options.Seconds : 0.0f;
    }

    // Where on the path it should be now
    float PathMove::GetDistance() const {
        const float eased = m_Options.Seconds ? m_Options.Ease.Apply((float)m_Part) : (float)m_Part;
        const float start = m_IsFirstWay || m_Path.IsClosed() ? m_Options.StartsAt : 0.0f;

        return start + GetWayLength() * (m_IsWayBack ? 1.0f - eased : eased);
    }

    // An easing can go past an end, and there it goes straight on
    Vec3f PathMove::GetPlaceAt(float distance) const {
        if (m_Path.IsClosed())
            return m_Path.GetPoint(distance);

        const float onPath = std::clamp(distance, 0.0f, m_Path.GetLength());
        return m_Path.GetPoint(onPath) + m_Path.GetDirection(onPath) * Vec3f(distance - onPath);
    }

    // First back to where it should be, so what is blocked or pushed comes later and never hurries
    Vec3f PathMove::FindNextPlace(const Vec3f& place, float dt) {
        const Vec3f current = GetPlaceAt(GetDistance());
        const bool jumpsThere = !std::exchange(m_HasBegun, true) && m_Options.Seconds;
        if (jumpsThere)
            JumpTo(current);

        const Vec3f gap = jumpsThere ? Vec3f() : GetWay(place, current);
        const float speed = GetSpeed();
        const float seconds = speed > 0.0f ? Vec3f::Magnitude(gap) / speed : 0.0f;

        m_IsOnPath = seconds <= dt;
        if (!m_IsOnPath)
            return place + gap * Vec3f(dt / seconds);

        Advance(dt - seconds);
        return GetPlaceAt(GetDistance());
    }

    void PathMove::Advance(double seconds) {
        const bool canRepeat = GetSecondsFor(m_Path.GetLength()) >= ShortestSeconds;
        while (true) {
            const double left = GetWaySeconds() * (1.0 - m_Part);
            if (seconds * LongestLastStep < left) {
                m_Part += seconds / GetWaySeconds();
                return;
            }

            m_Part = 1.0;
            if (!canRepeat && m_WaysLeft != Forever)
                GoToLastWay();
            if (m_WaysLeft == 1 || !canRepeat)
                return;

            seconds = std::max(seconds - left, 0.0);
            StartNextWay();
        }
    }

    // As Change does it: back on the same way, or from the start once more
    void PathMove::StartNextWay() {
        if (m_WaysLeft != Forever)
            m_WaysLeft--;

        m_Part = 0.0;
        m_IsFirstWay = false;
        m_IsWayBack = m_Options.GoesBack && !m_IsWayBack;
        if (!m_Options.GoesBack && !m_Path.IsClosed())
            JumpTo(m_Path.GetPoint(0.0f));
    }

    // To the end of it, as if all of them were over
    void PathMove::GoToLastWay() {
        m_WaysLeft = 1;
        m_Part = 1.0;
        m_IsFirstWay = false;
        m_IsWayBack = EndsAtStart();
    }

    bool PathMove::EndsAtStart() const {
        return m_Options.GoesBack && m_Options.Times % 2 == 0;
    }

    bool PathMove::IsThere(const Vec3f& place) const {
        return m_IsOnPath && m_WaysLeft == 1 && m_Part == 1.0 && IsClose(place, GetPlaceAt(GetDistance()));
    }

    Vec3f PathMove::GetGoal(const Vec3f& place) const {
        if (m_Options.Times == Forever)
            return place;
        if (m_Path.IsClosed())
            return m_Path.GetPoint(m_Options.StartsAt);

        return m_Path.GetPoint(EndsAtStart() ? 0.0f : m_Path.GetLength());
    }

    Vec3f PathMove::GetDirection() const {
        if (!m_IsOnPath)
            return EntityMove::GetDirection();

        return m_Path.GetDirection(GetDistance()) * Vec3f(m_IsWayBack ? -1.0f : 1.0f);
    }
}
