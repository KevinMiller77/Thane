#pragma once

#include <optional>
#include <vector>

#include "EntityMove.h"
#include "Path.h"

namespace Thane {
    class PathComponent;

    class PathMove : public EntityMove {
    public:
        static Ref<EntityMove> Create(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner = nullptr);

        PathMove(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner);
        PathMove(const Entity& entity, const Vec3f& goal, const MoveToOptions& options, const Ref<ScriptOwner>& owner);

        const char* GetName() const override { return m_Goal ? MotionCalls::MoveTo : MotionCalls::MoveAlong; }
        Ref<EntityMove> Copy() const override { return CreateRef<PathMove>(*this); }
        Entity GetCarrier() const override { return m_PathEntity.IsPartOf(GetEntity()) ? Entity() : m_PathEntity; }

        void Begin() override;
        float GetProgress() const override;
        float GetSecondsLeft() const override;
        bool HasLostFunction() const override;
        void LetGoOfFunctions() override;

    protected:
        std::optional<Vec3f> FindNextPlace(const Vec3f& place, float dt) override;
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

        void BeginWayToGoal(const Vec3f& place);
        void FindStart();
        void PlaceStart();

        static bool IsFlat(const PathComponent& component);
        void TakePathOf(const Entity& pathEntity);
        bool UpdatePath();
        void KeepDistance(float fromStart);

        void SetLastOnPath(const Vec3f& place);
        void ForgetLastOfOtherParent();
        Vec3f GetLastOnPath() const;

        float GetDone() const;
        float GetDistance() const;
        Vec3f GetPlaceAt(float distance) const;

        void Advance(double seconds);
        void StartNextWay();
        void GoToLastWay();
        bool EndsAtStart() const;
        void NotePassedPoints();

        Path m_Path;
        Entity m_PathEntity;
        uint32_t m_PathVersion = 0;
        uint32_t m_PlacedVersion = 0;
        MoveAlongOptions m_Options;
        OwnedFunction<void(int point)> m_OnPoint;

        std::optional<Vec3f> m_Goal;
        float m_StopsAt = 0.0f;

        int m_WaysLeft;
        double m_Part = 0.0;
        bool m_IsFirstWay = true;
        bool m_IsWayBack = false;

        bool m_HasStart = false;
        bool m_HasSetOut = false;
        bool m_IsOnPath = false;
        std::optional<Vec3f> m_LastOnPath;
        Entity m_LastParent;
        std::optional<Vec3f> m_FlatPlace;

        float m_FarthestDone = 0.0f;
        std::vector<int> m_PassedPoints;
    };
}
