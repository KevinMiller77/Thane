#pragma once

#include <limits>

#include "EntityMove.h"

namespace Thane {
    class FollowMove : public EntityMove {
    public:
        static Ref<EntityMove> Create(const Entity& entity, const Entity& target, const FollowOptions& options, const Ref<ScriptOwner>& owner = nullptr);

        FollowMove(const Entity& entity, const Entity& target, const FollowOptions& options, const Ref<ScriptOwner>& owner);

        const char* GetName() const override { return MotionCalls::Follow; }
        Ref<EntityMove> Copy() const override { return CreateRef<FollowMove>(*this); }
        Entity GetWhoMovesFirst() const override { return m_Target; }

        float GetProgress() const override { return IsRunning() ? 0.0f : 1.0f; }
        float GetSecondsLeft() const override { return IsRunning() ? std::numeric_limits<float>::infinity() : 0.0f; }

    protected:
        std::optional<Vec3f> FindNextPlace(const Vec3f& place, float dt) override;
        bool IsThere(const Vec3f& place) const override { return false; }
        Vec3f GetGoal(const Vec3f& place) const override { return place; }

    private:
        Entity m_Target;
        float m_Speed;
        float m_StopsAt;
    };
}
