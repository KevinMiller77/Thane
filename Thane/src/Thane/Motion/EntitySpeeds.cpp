#include "EntitySpeeds.h"

#include <cmath>

#include <Scene/Components.h>
#include <Scene/Entity.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

namespace Thane {
    // They stay the same for a whole frame, as the speed of the scene does
    void EntitySpeeds::BeginFrame(Scene& scene, float sceneSpeed) {
        m_SceneSpeed = sceneSpeed;
        m_ByEntity.clear();

        for (entt::entity handle : scene.GetView<SpeedComponent>()) {
            const Entity entity(handle, &scene);
            m_ByEntity[entity.GetID()] = GetSpeedOrReport(entity);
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

    // Times that of its parents
    float EntitySpeeds::GetOwn(const Entity& entity) const {
        float speed = 1.0f;
        if (m_ByEntity.empty())
            return speed;

        for (Entity part = entity; part.IsValid(); part = part.GetParent()) {
            const auto own = m_ByEntity.find(part.GetID());
            if (own != m_ByEntity.end())
                speed *= own->second;
        }

        return speed;
    }
}
