#pragma once

#include "EntityMove.h"
#include "Path.h"

namespace Thane {
    class PathMove : public EntityMove {
    public:
        static Ref<EntityMove> Create(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner = nullptr);

        PathMove(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

    protected:
        const char* GetName() const override { return MotionCalls::MoveAlong; }

        Vec3f FindNextPlace(const Vec3f& place, float dt) override;
        bool IsThere(const Vec3f& place) const override;
        Vec3f GetGoal(const Vec3f& place) const override;
        Vec3f GetDirection() const override;
        void RunToEnd() override;

    private:
        float GetWayLength() const;
        float GetWaySeconds() const { return GetSecondsFor(GetWayLength()); }
        float GetSecondsFor(float length) const { return m_Options.Seconds ? *m_Options.Seconds : length / *m_Options.Speed; }
        float GetSpeed() const;

        float GetDistance() const;
        Vec3f GetPlaceAt(float distance) const;

        void Advance(double seconds);
        void StartNextWay();
        void GoToLastWay();
        bool EndsAtStart() const;

        Path m_Path;
        MoveAlongOptions m_Options;

        int m_WaysLeft;
        double m_Part = 0.0;
        bool m_IsFirstWay = true;
        bool m_IsWayBack = false;

        bool m_HasBegun = false;
        bool m_IsOnPath = false;
    };
}
