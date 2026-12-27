#pragma once

#include "EntityMove.h"

namespace Thane {
    class StraightMove : public EntityMove {
    public:
        static Ref<EntityMove> Create(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner = nullptr);

        StraightMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner);

        const char* GetName() const override { return MotionCalls::MoveTo; }
        Ref<EntityMove> Copy() const override { return CreateRef<StraightMove>(*this); }

        float GetProgress() const override { return m_Progress; }
        float GetSecondsLeft() const override;

    protected:
        Vec3f GetDirection() const override;
        void NoteStep(const Vec3f& place) override;
        void RunToEnd() override;

        std::optional<Vec3f> FindNextPlace(const Vec3f& place, float dt) override;
        bool IsThere(const Vec3f& place) const override;
        Vec3f GetGoal(const Vec3f& place) const override { return GetStop(place, m_Goal, m_StopsAt); }

    private:
        float GetDistanceLeft(const Vec3f& place) const;

        Vec3f m_Goal;
        float m_Speed;
        float m_StopsAt;

        std::optional<float> m_WholeDistance;
        float m_Progress = 0.0f;
        bool m_IsLastStep = false;
    };
}
