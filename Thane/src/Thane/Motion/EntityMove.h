#pragma once

#include <cstdint>
#include <optional>

#include <Math/Math.h>
#include <Scene/Entity.h>
#include <Scene/OwnedFunction.h>

#include "FieldAnimations.h"
#include "ListedTask.h"
#include "MoveBasics.h"
#include "MoveOptions.h"

namespace Thane {
    class EntityMove : public ListedTask {
    public:
        EntityMove(const Entity& entity, const MoveBasics& basics, const Ref<ScriptOwner>& owner);

        virtual const char* GetName() const = 0;
        const Entity& GetEntity() const { return m_Entity; }

        bool CanStart() const;
        bool IsGone() const { return m_InScene.expired() || !m_Entity.IsValid(); }
        bool WasThereAtEnd() const { return m_Arrival != Arrival::NotYet; }
        virtual bool HasLostFunction() const;
        virtual Ref<EntityMove> Copy() const = 0;

        virtual Entity GetCarrier() const { return {}; }
        virtual Entity GetWhoMovesFirst() const { return GetCarrier(); }
        bool TakeTurn(uint32_t step);
        bool HasHadTurn(uint32_t step) const { return m_LastStep == step; }

        virtual void Begin() {}
        void BeginStep(float dt);
        void EndStep(float dt);
        void GiveUp();
        void Stop() override;

        void AddTime(float seconds) override {}
        bool IsDue() const override { return false; }
        double GetPartOfFrame(float frameSeconds) const override { return 0.0; }
        void RunWhenDue() override {}
        void LetGoOfFunctions() override;

    protected:
        static constexpr float LongestLastStep = 1.001f;
        static constexpr float CloseGap = 0.01f;

        virtual std::optional<Vec3f> FindNextPlace(const Vec3f& place, float dt) = 0;
        virtual bool IsThere(const Vec3f& place) const = 0;
        virtual Vec3f GetGoal(const Vec3f& place) const = 0;
        virtual Vec3f GetDirection() const { return GetOwnWay(m_To); }
        virtual void NoteStep(const Vec3f& place) {}

        void RunToEnd() override;

        bool IsIn2D() const;
        Vec3f GetWay(const Vec3f& from, const Vec3f& to) const;
        Vec3f GetPlace() const;
        Vec3f GetWayInPhysics(const Entity& other) const;
        Vec3f GetMissedRide() const;
        Vec3f GetStop(const Vec3f& from, const Vec3f& goal, float stopsAt) const;
        bool IsClose(const Vec3f& place, const Vec3f& goal) const;
        void JumpTo(const Vec3f& place);
        void SetCarried(const Vec3f& way) { m_Carried = GetWay({}, way); }

    private:
        enum class Arrival { NotYet, GivenUp, WithoutItsRide, AtGoal };

        Vec3f GetOwnWay(const Vec3f& place) const { return place - m_From - m_Carried; }
        float GetOwnSeconds(float dt) const;
        bool IsCarriedInCircle() const;

        void NoteRide();
        Vec3f GetWayRidden() const;

        void GoTo(const Vec3f& place, float seconds);
        void GiveVelocity(const Vec2f& velocity);
        void StandStill();
        void TurnAlong();
        void EndWithoutWay();
        void ReportWhenBlocked(const Vec3f& place, float dt);

        Entity m_Entity;
        std::weak_ptr<FieldAnimations> m_InScene;

        bool m_TurnsAlong;
        float m_TurnOffset;

        OwnedFunction<void()> m_OnDone;
        OwnedFunction<void()> m_OnBlocked;
        float m_BlockedAfter;

        Vec3f m_From;
        Vec3f m_To;
        Vec3f m_Carried;

        Entity m_RidesOn;
        Vec3f m_Ride;
        Vec3f m_RideFrom;

        uint32_t m_LastStep = 0;
        float m_StepSeconds = 0.0f;
        float m_SecondsBlocked = 0.0f;
        bool m_HasReportedBlocked = false;

        std::optional<Vec2f> m_GivenVelocity;
        bool m_HasWarnedAboutVelocity = false;
        Arrival m_Arrival = Arrival::NotYet;
    };
}
