#pragma once

#include <cstdint>
#include <set>
#include <unordered_map>

namespace Thane {
    class Entity;
    class Scene;

    class EntitySpeeds {
    public:
        void BeginFrame(Scene& scene, float sceneSpeed, bool countsSteps);

        float Get(const Entity& entity) const;
        float GetInStep(const Entity& entity) const;
        float GetOfSteps() const { return m_StepSpeed; }
        static bool WillIgnoreSceneSpeed(const Entity& entity);
        bool StandsStill(const Entity& entity) const { return GetOwn(entity).Speed == 0.0f; }

    private:
        struct OwnSpeed {
            float Speed = 1.0f;
            bool IgnoresSceneSpeed = false;
        };

        OwnSpeed GetOwn(const Entity& entity) const;
        float GetSpeedOrReport(const Entity& entity);

        float m_SceneSpeed = 1.0f;
        float m_StepSpeed = 1.0f;
        bool m_CountsSteps = false;
        std::unordered_map<uint32_t, OwnSpeed> m_ByEntity;
        std::set<uint32_t> m_Reported;
    };
}
