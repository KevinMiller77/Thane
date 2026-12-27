#include "EntityMove.h"

#include <utility>

#include <Physics/PhysicsWorld2D.h>
#include <Scene/Components.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

namespace Thane {
    EntityMove::EntityMove(const Entity& entity, const std::function<void()>& onDone, const Ref<ScriptOwner>& owner)
        : ListedTask(false, owner), m_Entity(entity), m_OnDone(onDone) {}

    bool EntityMove::CanStart() const {
        if (!m_Entity.IsValid())
            LOG_ERR("[Motion] %s is given an entity that isn't there, so nothing is started\n", GetName());

        return m_Entity.IsValid();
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

    void EntityMove::BeginStep(float dt) {
        const Vec3f place = GetPlace();
        GoTo(place + GetWay(place, FindNextPlace(place, dt)), dt);
    }

    // With a mover the physics takes it there, and may stop it on the way
    void EntityMove::GoTo(const Vec3f& place, float dt) {
        if (m_Entity.HasComponent<MoverComponent2D>()) {
            const Vec3f velocity = (place - GetPlace()) * Vec3f(1.0f / dt);
            m_GivenVelocity = Vec2f(velocity.X, velocity.Y);
            m_Entity.GetComponent<MoverComponent2D>().Velocity = *m_GivenVelocity;
            return;
        }

        const Vec3f from = m_Entity.GetComponent<TransformComponent>().Translation;
        m_Entity.SetWorldTranslation(place);
        m_Entity.GetScene()->GetPhysics().NoteMove(m_Entity, from);
    }

    void EntityMove::EndStep() {
        const Vec3f place = GetPlace();
        NoteStep(place);
        if (!IsThere(place))
            return;

        m_HasArrived = true;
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
        if (m_Entity.IsValid()) {
            if (!m_HasArrived)
                m_Entity.SetWorldTranslation(GetPlace() + GetWay(GetPlace(), GetGoal(GetPlace())));

            m_OnDone();
        }

        LetGoOfFunctions();
    }

    void EntityMove::LetGoOfFunctions() {
        m_OnDone = OwnedFunction<void()>();
    }
}
