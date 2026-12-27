#include "EntitySpeeds.h"

#include <algorithm>
#include <cmath>

#include <Scene/Components.h>
#include <Scene/Entity.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

namespace Thane {
    // They stay the same for a whole frame, as the speed of the scene does. The steps are those of the fastest:
    // what ignores a slow scene needs all of them, and then the others get less time in each
    void EntitySpeeds::BeginFrame(Scene& scene, float sceneSpeed, bool countsSteps) {
        m_SceneSpeed = m_StepSpeed = sceneSpeed;
        m_CountsSteps = countsSteps;
        m_ByEntity.clear();

        for (entt::entity handle : scene.GetView<SpeedComponent>()) {
            const Entity entity(handle, &scene);
            const bool ignoresSceneSpeed = entity.GetComponent<SpeedComponent>().IgnoresSceneSpeed;
            m_ByEntity[entity.GetID()] = { GetSpeedOrReport(entity), ignoresSceneSpeed };
            if (ignoresSceneSpeed)
                m_StepSpeed = std::max(m_StepSpeed, 1.0f);
        }
    }

    // An easing can swing past 0, and then a freeze goes on
    float EntitySpeeds::GetSpeedOrReport(const Entity& entity) {
        const float speed = entity.GetComponent<SpeedComponent>().Speed;
        if (std::isfinite(speed) && speed >= 0.0f)
            return speed;

        const float used = std::isfinite(speed) ? 0.0f : 1.0f;
        if (m_Reported.insert(entity.GetID()).second)
            LOG_ERR("[Motion] %s can't have the speed %.2f, so it has %.0f. Time doesn't run backwards, and at 0 it stands still\n", entity.GetName().c_str(), speed, used);

        return used;
    }

    // How much of the app's time it gets
    float EntitySpeeds::Get(const Entity& entity) const {
        const OwnSpeed own = GetOwn(entity);
        return own.IgnoresSceneSpeed ? own.Speed : own.Speed * m_SceneSpeed;
    }

    // How much of a step it gets. The steps of a layer don't follow the scene, so there only its own speed counts
    float EntitySpeeds::GetInStep(const Entity& entity) const {
        const OwnSpeed own = GetOwn(entity);
        if (!m_CountsSteps || m_StepSpeed == 0.0f)
            return own.Speed;

        return own.Speed * ((own.IgnoresSceneSpeed ? 1.0f : m_SceneSpeed) / m_StepSpeed);
    }

    // From the next frame on. In OnCreate the first frame of an entity hasn't begun, so its components are asked
    bool EntitySpeeds::WillIgnoreSceneSpeed(const Entity& entity) {
        for (Entity part = entity; part.IsValid(); part = part.GetParent()) {
            if (part.HasComponent<SpeedComponent>() && part.GetComponent<SpeedComponent>().IgnoresSceneSpeed)
                return true;
        }

        return false;
    }

    // Times that of its parents. When a parent ignores the speed of the scene, it does too
    EntitySpeeds::OwnSpeed EntitySpeeds::GetOwn(const Entity& entity) const {
        OwnSpeed all;
        if (m_ByEntity.empty())
            return all;

        for (Entity part = entity; part.IsValid(); part = part.GetParent()) {
            const auto own = m_ByEntity.find(part.GetID());
            if (own == m_ByEntity.end())
                continue;

            all.Speed *= own->second.Speed;
            all.IgnoresSceneSpeed |= own->second.IgnoresSceneSpeed;
        }

        return all;
    }
}
