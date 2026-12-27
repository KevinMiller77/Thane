#pragma once

#include <optional>
#include <vector>

#include "EntityMove.h"
#include "Path.h"

namespace Thane {
    class PathMove : public EntityMove {
    public:
        static Ref<EntityMove> Create(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner = nullptr);

        PathMove(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner);
        PathMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;
        void LetGoOfFunctions() override;

    protected:
        const char* GetName() const override { return m_Goal ? MotionCalls::MoveTo : MotionCalls::MoveAlong; }

        Vec3f FindNextPlace(const Vec3f& place, float dt) override;
        bool IsThere(const Vec3f& place) const override;
        Vec3f GetGoal(const Vec3f& place) const override;
        Vec3f GetDirection() const override;
        void NoteStep(const Vec3f& place) override;
        void RunToEnd() override;

    private:
        float GetWayLength() const;
        float GetWaySeconds() const { return GetSecondsFor(GetWayLength()); }
        float GetSecondsFor(float length) const { return m_Options.Seconds ? *m_Options.Seconds : length / *m_Options.Speed; }
        float GetSpeed() const;

        void Begin(const Vec3f& place);
        Vec3f GetStop(const Vec3f& place) const;

        float GetDone() const;
        float GetDistance() const;
        Vec3f GetPlaceAt(float distance) const;

        void Advance(double seconds);
        void StartNextWay();
        void GoToLastWay();
        bool EndsAtStart() const;
        void NotePassedPoints();

        Path m_Path;
        MoveAlongOptions m_Options;
        OwnedFunction<void(int point)> m_OnPoint;

        std::optional<Vec3f> m_Goal;
        float m_StopsAt = 0.0f;

        int m_WaysLeft;
        double m_Part = 0.0;
        bool m_IsFirstWay = true;
        bool m_IsWayBack = false;

        bool m_HasBegun = false;
        bool m_IsOnPath = false;

        float m_FarthestDone = 0.0f;
        std::vector<int> m_PassedPoints;
    };
}
