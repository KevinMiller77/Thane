#pragma once

#include <cstdint>
#include <set>
#include <unordered_map>

namespace Thane {
    class Entity;
    class Scene;

    class EntitySpeeds {
    public:
        void BeginFrame(Scene& scene, float sceneSpeed);

        float Get(const Entity& entity) const { return GetOwn(entity) * m_SceneSpeed; }
        float GetInStep(const Entity& entity) const { return GetOwn(entity); }
        bool StandsStill(const Entity& entity) const { return GetOwn(entity) == 0.0f; }

    private:
        float GetOwn(const Entity& entity) const;
        float GetSpeedOrReport(const Entity& entity);

        float m_SceneSpeed = 1.0f;
        std::unordered_map<uint32_t, float> m_ByEntity;
        std::set<uint32_t> m_Reported;
    };
}
