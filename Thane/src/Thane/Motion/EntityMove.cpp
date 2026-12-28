#include "EntityMove.h"

#include <cmath>
#include <utility>

#include <Physics/PhysicsWorld2D.h>
#include <Scene/Components.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

#include "EntityMoves.h"

namespace Thane {
    static constexpr float s_BlockedPart = 0.1f;

    EntityMove::EntityMove(const Entity& entity, const MoveBasics& basics, const Ref<ScriptOwner>& owner)
        : ListedTask(false, owner), m_Entity(entity), m_TurnsAlong(basics.TurnsAlong), m_TurnOffset(basics.TurnOffset),
          m_OnDone(basics.OnDone), m_OnBlocked(basics.OnBlocked), m_BlockedAfter(basics.BlockedAfter) {
        if (m_Entity.IsValid())
            m_InScene = m_Entity.GetScene()->GetFieldAnimations();
    }

    bool EntityMove::CanStart() const {
        if (!m_Entity.IsValid())
            LOG_ERR("[Motion] %s is given an entity that isn't there, so nothing is started\n", GetName());
        else if (IsCarriedInCircle())
            LOG_ERR("[Motion] %s is to go along the path of %s, which already goes along with it, so nothing is started\n", m_Entity.GetName().c_str(), GetCarrier().GetName().c_str());
        else
            return true;

        return false;
    }

    // Both would get faster with each step
    bool EntityMove::IsCarriedInCircle() const {
        return m_Entity.GetScene()->GetEntityMoves().IsCarriedBy(GetCarrier(), m_Entity);
    }

    // What has a mover, and what an orthographic camera shows as a picture. There Z stays what it is
    bool EntityMove::IsIn2D() const {
        if (m_Entity.HasComponent<MoverComponent2D>())
            return true;

        const Entity camera = m_Entity.GetScene()->GetMainCamera();
        const bool isSeenInDepth = camera && camera.GetComponent<CameraComponent>().Camera.GetProjectionType() == SceneCamera::ProjectionType::Perspective;

        return !isSeenInDepth && !m_Entity.HasComponent<MeshComponent>();
    }

    Vec3f EntityMove::GetPlace() const {
        return m_Entity.GetWorldTransform().Translation;
    }

    Vec3f EntityMove::GetWay(const Vec3f& from, const Vec3f& to) const {
        const Vec3f way = to - from;
        return IsIn2D() ? Vec3f(way.X, way.Y, 0.0f) : way;
    }

    static Vec3f GetWayOfMover(const Entity& root, float dt) {
        if (!root || !root.HasComponent<MoverComponent2D>())
            return {};

        const Vec2f way = root.GetScene()->GetPhysics().GetWay(root, dt);
        return { way.X, way.Y, 0.0f };
    }

    // Another one that has a mover only gets there in the physics, right after this, in its own time. So does what this one is
    // a child of, and takes it along. Seen from there, the other one goes that much less, and what stands still in the world goes back
    Vec3f EntityMove::GetWayInPhysics(const Entity& other) const {
        const Entity root = other ? other.GetRoot() : Entity();
        if (root == m_Entity.GetRoot())
            return {};

        return GetWayOfMover(root, m_StepSeconds) - m_Ride;
    }

    // What it is a child of takes it along in the physics
    void EntityMove::NoteRide() {
        const Entity root = m_Entity.GetRoot();
        m_RidesOn = root != m_Entity && root.HasComponent<MoverComponent2D>() ? root : Entity();
        m_Ride = GetWayOfMover(m_RidesOn, m_StepSeconds);
        m_RideFrom = m_RidesOn ? m_RidesOn.GetComponent<TransformComponent>().Translation : Vec3f();
    }

    Vec3f EntityMove::GetWayRidden() const {
        return m_RidesOn.IsValid() ? m_RidesOn.GetComponent<TransformComponent>().Translation - m_RideFrom : Vec3f();
    }

    // A wall can have stopped what it is a child of
    Vec3f EntityMove::GetMissedRide() const {
        return m_Ride - GetWayRidden();
    }

    // On the straight way, as far before the goal as is close enough. Where it is, if that is close enough already
    Vec3f EntityMove::GetStop(const Vec3f& from, const Vec3f& goal, float stopsAt) const {
        const Vec3f way = GetWay(from, goal);
        const float distance = Vec3f::Magnitude(way);

        return distance > stopsAt ? from + way * Vec3f((distance - stopsAt) / distance) : from;
    }

    // False if it had one in this step already
    bool EntityMove::TakeTurn(uint32_t step) {
        return std::exchange(m_LastStep, step) != step;
    }

    // Its entity is still there, so it isn't lost when that goes later
    void EntityMove::GiveUp() {
        Stop();
        if (m_Arrival == Arrival::NotYet)
            m_Arrival = Arrival::GivenUp;
    }

    // What it goes along or after is gone, so it can't go on trying. OnBlocked can remove its entity, and then it is lost
    void EntityMove::EndWithoutWay() {
        const OwnedFunction<void()> onBlocked = m_OnBlocked;
        Stop();
        onBlocked();
        if (!IsGone())
            GiveUp();
    }

    float EntityMove::GetOwnSeconds(float dt) const {
        return dt * m_Entity.GetScene()->GetEntitySpeeds().GetInStep(m_Entity);
    }

    // What stands still is moved too, because the ship that carries it goes on
    void EntityMove::BeginStep(float dt) {
        const float seconds = GetOwnSeconds(dt);
        m_StepSeconds = dt;
        NoteRide();
        m_From = GetPlace();
        const std::optional<Vec3f> next = FindNextPlace(m_From, seconds);
        if (!next) {
            EndWithoutWay();
            return;
        }

        m_To = m_From + GetWay(m_From, *next);

        GoTo(m_To, seconds);
        if (m_TurnsAlong && seconds > 0.0f)
            TurnAlong();
    }

    // A teleport, so what is on the way isn't noticed and it isn't drawn as a slide
    void EntityMove::JumpTo(const Vec3f& place) {
        m_Entity.SetWorldTranslation(GetPlace() + GetWay(GetPlace(), place));
        m_From = GetPlace();
    }

    // A wall beside the goal keeps a mover a tiny bit away from it
    bool EntityMove::IsClose(const Vec3f& place, const Vec3f& goal) const {
        return Vec3f::Magnitude(GetWay(place, goal)) <= CloseGap;
    }

    // With a mover the physics takes it there, and may stop it on the way. The way of a ship isn't slower for who is,
    // so in their little time it would be a huge velocity. It is given to the physics as a way instead
    void EntityMove::GoTo(const Vec3f& place, float seconds) {
        if (m_Entity.HasComponent<MoverComponent2D>()) {
            const bool isSlowed = seconds < m_StepSeconds;
            if (isSlowed)
                m_Entity.GetScene()->GetPhysics().Carry(m_Entity, { m_Carried.X, m_Carried.Y });

            const Vec3f way = place - m_From - (isSlowed ? m_Carried : Vec3f());
            GiveVelocity(seconds > 0.0f ? Vec2f(way.X, way.Y) * (1.0f / seconds) : Vec2f());
            return;
        }

        m_GivenVelocity.reset();
        const Vec3f from = m_Entity.GetComponent<TransformComponent>().Translation;
        m_Entity.SetWorldTranslation(place);
        m_Entity.GetScene()->GetPhysics().NoteMove(m_Entity, from);
    }

    void EntityMove::GiveVelocity(const Vec2f& given) {
        Vec2f& velocity = m_Entity.GetComponent<MoverComponent2D>().Velocity;
        if (m_GivenVelocity && velocity != *m_GivenVelocity && !std::exchange(m_HasWarnedAboutVelocity, true))
            LOG_WRN("[Motion] A script sets the Velocity of %s while %s moves it, so it is overwritten. Stop it first\n", m_Entity.GetName().c_str(), GetName());

        velocity = given;
        m_GivenVelocity = given;
    }

    // It looks where it goes. Without a way it keeps looking where it did
    void EntityMove::TurnAlong() {
        const Vec3f direction = GetDirection();
        const float flat = std::hypot(direction.X, direction.Z);
        if (Vec3f::Magnitude(direction) == 0.0f)
            return;

        Vec3f rotation = { std::atan2(direction.Y, flat), std::atan2(-direction.X, -direction.Z) + m_TurnOffset, 0.0f };
        if (IsIn2D())
            rotation = { 0.0f, 0.0f, std::atan2(direction.Y, direction.X) + m_TurnOffset };

        m_Entity.SetWorldRotation(rotation);
    }

    // A wall that it slides along can bring it further, so what counts is whether it gets nearer to where it should be.
    // The way that it is only carried doesn't count
    void EntityMove::ReportWhenBlocked(const Vec3f& place, float dt) {
        const Vec3f wanted = GetOwnWay(m_To);
        const bool isBlocked = Vec3f::Dot(GetOwnWay(place), wanted) < Vec3f::Dot(wanted, wanted) * s_BlockedPart;
        m_SecondsBlocked = isBlocked ? m_SecondsBlocked + dt : 0.0f;
        m_HasReportedBlocked = m_HasReportedBlocked && isBlocked;

        const bool isLongEnough = m_SecondsBlocked + dt * 0.5f >= m_BlockedAfter;
        if (isBlocked && isLongEnough && !std::exchange(m_HasReportedBlocked, true))
            m_OnBlocked();
    }

    // What stands still neither arrives nor is blocked. Where it was taken in the physics isn't its own way.
    // What wasn't taken as far as it should is put there at the end
    void EntityMove::EndStep(float dt) {
        const float seconds = GetOwnSeconds(dt);
        if (seconds <= 0.0f)
            return;

        const Vec3f place = GetPlace();
        const bool isThere = IsThere(place);
        if (isThere)
            m_Arrival = IsClose(GetMissedRide(), {}) ? Arrival::AtGoal : Arrival::WithoutItsRide;

        ReportWhenBlocked(place - GetWayRidden(), seconds);
        if (IsRunning() && m_Entity.IsValid())
            NoteStep(place);

        if (isThere && IsRunning() && m_Entity.IsValid())
            Finish();
    }

    // At once, so what a script sets right after it stays, for a push back
    void EntityMove::Stop() {
        ListedTask::Stop();
        StandStill();
    }

    // Only the speed it was given here. A script can have set another one since
    void EntityMove::StandStill() {
        const std::optional<Vec2f> given = std::exchange(m_GivenVelocity, std::nullopt);
        if (!given || !m_Entity.IsValid() || !m_Entity.HasComponent<MoverComponent2D>())
            return;

        Vec2f& velocity = m_Entity.GetComponent<MoverComponent2D>().Velocity;
        if (velocity == *given)
            velocity = {};
    }

    // One that didn't get there by itself is put there
    void EntityMove::RunToEnd() {
        StandStill();
        const Arrival arrival = std::exchange(m_Arrival, Arrival::AtGoal);
        if (m_Entity.IsValid()) {
            if (arrival != Arrival::AtGoal)
                JumpTo(GetGoal(GetPlace()));

            m_OnDone();
        }

        LetGoOfFunctions();
    }

    // One that was never given isn't lost
    bool EntityMove::HasLostFunction() const {
        return m_OnDone.HasLostOwner() || m_OnBlocked.HasLostOwner();
    }

    void EntityMove::LetGoOfFunctions() {
        m_OnDone = OwnedFunction<void()>();
        m_OnBlocked = OwnedFunction<void()>();
    }
}
