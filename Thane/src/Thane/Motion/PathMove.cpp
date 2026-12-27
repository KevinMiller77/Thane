#include "PathMove.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Scene/Components.h>
#include <Utils/Logging.h>

#include "PathComponent.h"

namespace Thane {
    Str( OnPoint );

    static constexpr float s_SamePlacePart = 0.000001f;

    // Null if it can't be, and then an error says why
    Ref<EntityMove> PathMove::Create(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner) {
        if (path.GetPoints().empty())
            LOG_ERR("[Motion] %s is given a path without points, so nothing moves\n", MotionCalls::MoveAlong);
        else if (!std::isfinite(options.StartsAt))
            LOG_ERR("[Motion] StartsAt of %s isn't a number, so nothing moves. It is a distance on the path\n", MotionCalls::MoveAlong);
        else if (CheckMoveTime(MotionCalls::MoveAlong, options.Speed, options.Seconds, options.Ease, options.Times) && CheckFunction(MotionCalls::MoveAlong, Str::OnPoint, options.OnPoint) && CheckFunctions(MotionCalls::MoveAlong, MoveBasics::From(options)))
            return CreateRef<PathMove>(entity, path, options, owner);

        return nullptr;
    }

    PathMove::PathMove(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, MoveBasics::From(options), owner), m_Path(path), m_Options(options), m_OnPoint(options.OnPoint), m_WaysLeft(options.Times) {
        m_Options.OnPoint = nullptr;
        m_Options.OnDone = m_Options.OnBlocked = nullptr;

        const Path::Source& source = path.GetSource();
        const Ref<FieldChanges> inScene = source.InScene.lock();
        if (!inScene || !entity.IsValid() || entity.GetScene()->GetFieldChanges() != inScene)
            return;

        const Entity pathEntity((entt::entity)source.EntityID, entity.GetScene());
        const bool isStillItsPath = pathEntity.HasComponent<PathComponent>() && pathEntity.GetComponent<PathComponent>().GetVersion() == source.Version;
        if (isStillItsPath)
            TakePathOf(pathEntity);
    }

    // As it is now. A path that was kept is only a line once its entity has got another one
    void PathMove::TakePathOf(const Entity& pathEntity) {
        const PathComponent& component = pathEntity.GetComponent<PathComponent>();
        m_PathEntity = pathEntity;
        m_Path = component.GetPath();
        m_PathVersion = component.GetVersion();
    }

    // With Seconds, a way to a place is a path of its own, from where it is when it begins
    PathMove::PathMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner)
        : EntityMove(entity, MoveBasics::From(options), owner), m_Path({ goal }), m_Goal(goal), m_StopsAt(options.StopsAt), m_WaysLeft(1) {
        m_Options.Seconds = options.Seconds;
        m_Options.Ease = options.Ease;
    }

    void PathMove::LetGoOfFunctions() {
        EntityMove::LetGoOfFunctions();
        m_OnPoint = OwnedFunction<void(int)>();
    }

    // While its entity has no size. A path that is one point by itself isn't
    bool PathMove::IsFlat(const PathComponent& component) {
        return component.GetPath().GetLength() == 0.0f && component.GetPathFromEntity().GetLength() > 0.0f;
    }

    // The path of an entity can move, get larger and be replaced meanwhile. False if it is gone.
    // Its own path would run away from it, so that is only the line it was
    bool PathMove::UpdatePath() {
        if (m_PathEntity.IsPartOf(GetEntity()))
            m_PathEntity = {};
        if (!m_PathEntity)
            return true;
        if (!m_PathEntity.HasComponent<PathComponent>())
            return false;

        const PathComponent& component = m_PathEntity.GetComponent<PathComponent>();
        const Path& path = component.GetPath();
        if (path.GetPoints().empty())
            return false;
        if (component.GetPlacedVersion() == m_PlacedVersion)
            return true;

        m_FlatPlace.reset();
        if (IsFlat(component)) {
            m_FlatPlace = path.GetPoint(0.0f);
            return true;
        }

        const bool isAnother = component.GetVersion() != m_PathVersion;
        const float length = m_Path.GetLength(), larger = length > 0.0f ? path.GetLength() / length : 1.0f;
        const float fromStart = m_IsWayBack ? GetWayLength() - GetDone() : GetDone();
        TakePathOf(m_PathEntity);
        m_PlacedVersion = component.GetPlacedVersion();
        if (!m_HasStart) {
            FindStart();
            if (!m_Options.Seconds)
                m_LastOnPath.reset();
        }
        else if (isAnother) {
            KeepDistance(fromStart);
        }
        else {
            m_Options.StartsAt *= larger;
            m_FarthestDone *= larger;
        }

        return true;
    }

    // Along another path. It isn't carried there, it walks. With Seconds it keeps its part of the way instead, for the easing
    void PathMove::KeepDistance(float fromStart) {
        m_LastOnPath.reset();
        PlaceStart();

        const float length = GetWayLength(), done = m_IsWayBack ? length - fromStart : fromStart;
        if (!m_Options.Seconds)
            m_Part = length > 0.0f ? std::clamp(done / length, 0.0f, 1.0f) : 1.0f;

        m_FarthestDone = GetDone();
        m_PassedPoints.clear();
    }

    // A mover only gets there in the physics, right after this. Its children go with it anyway
    Vec3f PathMove::GetWayOfCarrier(float dt) const {
        const Entity root = m_PathEntity ? m_PathEntity.GetRoot() : Entity();
        if (!root || !root.HasComponent<MoverComponent2D>() || GetEntity().IsPartOf(root))
            return {};

        const Vec2f way = root.GetComponent<MoverComponent2D>().Velocity * dt;
        return { way.X, way.Y, 0.0f };
    }

    // Seen from its parent, who takes it along already, so nobody is carried twice
    void PathMove::SetLastOnPath(const Vec3f& place) {
        m_LastOnPath = GetEntity().GetPlaceSeenFromParent(place);
        m_LastParent = GetEntity().GetParent();
    }

    // Seen from another parent it would be somewhere else
    void PathMove::ForgetLastOfOtherParent() {
        if (m_LastParent != GetEntity().GetParent())
            m_LastOnPath.reset();
    }

    Vec3f PathMove::GetLastOnPath() const {
        return GetEntity().GetPlaceInWorld(*m_LastOnPath);
    }

    // From here on it is carried along. The path can have moved since it was given.
    // On something without a size it begins once that has one
    void PathMove::Begin() {
        if (m_PathEntity.HasComponent<PathComponent>()) {
            if (IsFlat(m_PathEntity.GetComponent<PathComponent>()))
                return;

            TakePathOf(m_PathEntity);
        }

        if (m_Path.GetPoints().empty())
            return;

        FindStart();
        SetLastOnPath(GetPlaceAt(GetDistance()));
    }

    void PathMove::FindStart() {
        if (m_Options.StartsAt == Path::Nearest)
            m_Options.StartsAt = m_Path.GetClosestDistance(GetPlace());

        PlaceStart();
        m_HasStart = true;
    }

    void PathMove::BeginWayToGoal(const Vec3f& place) {
        m_Path = Path({ place, GetStop(place) });
        SetLastOnPath(place);
    }

    // Round a closed path, and not beyond the ends of an open one
    void PathMove::PlaceStart() {
        const float length = m_Path.GetLength(), start = m_Options.StartsAt;
        const bool isRound = m_Path.IsClosed() && length > 0.0f;
        m_Options.StartsAt = isRound ? start - std::floor(start / length) * length : std::clamp(start, 0.0f, length);
    }

    Vec3f PathMove::GetStop(const Vec3f& place) const {
        const Vec3f way = GetWay(place, *m_Goal);
        const float distance = Vec3f::Magnitude(way);

        return distance > m_StopsAt ? place + way * Vec3f((distance - m_StopsAt) / distance) : place;
    }

    // At the end of the path as it is now. Without one it stays where it is
    void PathMove::RunToEnd() {
        if (GetEntity().IsValid() && !UpdatePath()) {
            m_Path = Path({ GetPlace() });
            m_FlatPlace.reset();
        }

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
        const bool isCut = m_HasStart && m_IsFirstWay && !m_Path.IsClosed();
        return m_Path.GetLength() - (isCut ? m_Options.StartsAt : 0.0f);
    }

    // Beside the path. The way it is on can have no length, and then it still isn't thrown there. 0 is without a limit
    float PathMove::GetSpeed() const {
        if (m_Options.Speed)
            return *m_Options.Speed;

        return *m_Options.Seconds > 0.0f ? m_Path.GetLength() / *m_Options.Seconds : 0.0f;
    }

    // How far on its way it should be now
    float PathMove::GetDone() const {
        return GetWayLength() * (m_Options.Seconds ? m_Options.Ease.Apply((float)m_Part) : (float)m_Part);
    }

    float PathMove::GetDistance() const {
        const float start = m_IsFirstWay || m_Path.IsClosed() ? m_Options.StartsAt : 0.0f;
        return start + (m_IsWayBack ? GetWayLength() - GetDone() : GetDone());
    }

    // An easing can go past an end, and there it goes straight on
    Vec3f PathMove::GetPlaceAt(float distance) const {
        if (m_Path.IsClosed())
            return m_Path.GetPoint(distance);

        const float onPath = std::clamp(distance, 0.0f, m_Path.GetLength());
        return m_Path.GetPoint(onPath) + m_Path.GetDirection(onPath) * Vec3f(distance - onPath);
    }

    // It is carried along with the path. Then first back to where it should be, so what is blocked or pushed comes later and never hurries.
    // While what it walks on has no size, it waits
    std::optional<Vec3f> PathMove::FindNextPlace(const Vec3f& place, float dt) {
        const bool isFirstStep = !std::exchange(m_HasSetOut, true);
        if (isFirstStep && m_Goal)
            BeginWayToGoal(place);
        if (!UpdatePath())
            return std::nullopt;

        ForgetLastOfOtherParent();
        const Vec3f ahead = GetWayOfCarrier(dt), current = (m_FlatPlace ? *m_FlatPlace : GetPlaceAt(GetDistance())) + ahead;
        const bool jumpsThere = isFirstStep && m_Options.Seconds;
        if (jumpsThere) {
            JumpTo(current - ahead);
            SetLastOnPath(current - ahead);
        }

        const Vec3f way = m_LastOnPath ? current - GetLastOnPath() : Vec3f(), carried = (jumpsThere ? GetPlace() : place) + way;
        SetCarried(way);
        SetLastOnPath(current);

        const Vec3f gap = jumpsThere || m_FlatPlace ? Vec3f() : GetWay(carried, current);
        const float speed = GetSpeed();
        const float seconds = speed > 0.0f ? Vec3f::Magnitude(gap) / speed : 0.0f;

        m_IsOnPath = !m_FlatPlace && seconds <= dt;
        if (!m_IsOnPath)
            return m_FlatPlace ? carried : carried + gap * Vec3f(dt / seconds);

        Advance(dt - seconds);
        const Vec3f next = GetPlaceAt(GetDistance()) + ahead;
        SetLastOnPath(next);

        return next;
    }

    void PathMove::Advance(double seconds) {
        const bool canRepeat = GetSecondsFor(m_Path.GetLength()) >= ShortestSeconds;
        while (true) {
            const double left = GetWaySeconds() * (1.0 - m_Part);
            if (seconds * LongestLastStep < left) {
                m_Part += seconds / GetWaySeconds();
                NotePassedPoints();
                return;
            }

            m_Part = 1.0;
            NotePassedPoints();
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
        m_FarthestDone = 0.0f;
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

    // The one that a way begins at isn't passed. An easing that swings back passes none twice
    void PathMove::NotePassedPoints() {
        const float done = GetDone(), length = m_Path.GetLength(), rounding = length * s_SamePlacePart;
        if (!m_OnPoint || done <= m_FarthestDone)
            return;

        const float start = GetDistance() - (m_IsWayBack ? -done : done);
        const std::vector<float> distances = m_Path.GetPointDistances();
        std::vector<std::pair<float, int>> passed;
        for (int round = 0; round < (m_Path.IsClosed() ? 2 : 1); round++) {
            for (size_t i = 0; i < distances.size(); i++) {
                const float distance = distances[i] + length * (float)round;
                const float onWay = m_IsWayBack ? start - distance : distance - start;
                if (onWay > m_FarthestDone + rounding && onWay <= done + rounding)
                    passed.push_back({ onWay, (int)i });
            }
        }

        std::sort(passed.begin(), passed.end());
        for (const auto& [onWay, point] : passed)
            m_PassedPoints.push_back(point);

        m_FarthestDone = done;
    }

    // Once it is really there, because a wall can have stopped it before
    void PathMove::NoteStep(const Vec3f& place) {
        if (!m_IsOnPath || !IsClose(place, GetLastOnPath()))
            return;

        const OwnedFunction<void(int)> onPoint = m_OnPoint;
        for (int point : std::exchange(m_PassedPoints, {})) {
            if (IsRunning() && GetEntity().IsValid())
                onPoint(point);
        }
    }

    bool PathMove::IsThere(const Vec3f& place) const {
        return m_IsOnPath && m_WaysLeft == 1 && m_Part == 1.0 && IsClose(place, GetLastOnPath());
    }

    Vec3f PathMove::GetGoal(const Vec3f& place) const {
        if (m_Options.Times == Forever)
            return place;
        if (m_Goal && !m_HasSetOut)
            return GetStop(place);
        if (m_FlatPlace)
            return *m_FlatPlace;
        if (m_Path.IsClosed())
            return m_Path.GetPoint(m_Options.StartsAt);

        return m_Path.GetPoint(EndsAtStart() ? 0.0f : m_Path.GetLength());
    }

    // MoveTo to where it stands already has no way, only what a rounding or a wall beside the goal has left
    Vec3f PathMove::GetDirection() const {
        if (m_Goal && m_Path.GetLength() <= CloseGap)
            return {};
        if (!m_IsOnPath)
            return EntityMove::GetDirection();

        return m_Path.GetDirection(GetDistance()) * Vec3f(m_IsWayBack ? -1.0f : 1.0f);
    }
}
