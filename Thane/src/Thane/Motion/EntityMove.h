#pragma once

#include <optional>

#include <Math/Math.h>
#include <Scene/Entity.h>
#include <Scene/OwnedFunction.h>

#include "ListedTask.h"
#include "MoveBasics.h"
#include "MoveOptions.h"

namespace Thane {
    class EntityMove : public ListedTask {
    public:
        EntityMove(const Entity& entity, const MoveBasics& basics, const Ref<ScriptOwner>& owner);

        const Entity& GetEntity() const { return m_Entity; }
        bool CanStart() const;

        void BeginStep(float dt);
        void EndStep(float dt);
        void Stop() override;

        void AddTime(float seconds) override {}
        bool IsDue() const override { return false; }
        double GetPartOfFrame(float frameSeconds) const override { return 0.0; }
        void RunWhenDue() override {}
        void LetGoOfFunctions() override;

    protected:
        static constexpr float LongestLastStep = 1.001f;
        static constexpr float CloseGap = 0.01f;

        virtual const char* GetName() const = 0;

        virtual Vec3f FindNextPlace(const Vec3f& place, float dt) = 0;
        virtual bool IsThere(const Vec3f& place) const = 0;
        virtual Vec3f GetGoal(const Vec3f& place) const = 0;
        virtual Vec3f GetDirection() const { return m_To - m_From; }
        virtual void NoteStep(const Vec3f& place) {}

        void RunToEnd() override;

        bool IsIn2D() const;
        Vec3f GetWay(const Vec3f& from, const Vec3f& to) const;
        Vec3f GetPlace() const;
        bool IsClose(const Vec3f& place, const Vec3f& goal) const;
        void JumpTo(const Vec3f& place);

    private:
        void GoTo(const Vec3f& place, float dt);
        void GiveVelocity(const Vec2f& velocity);
        void StandStill();
        void TurnAlong();
        void ReportWhenBlocked(const Vec3f& place, float dt);

        Entity m_Entity;
        bool m_TurnsAlong;
        float m_TurnOffset;

        OwnedFunction<void()> m_OnDone;
        OwnedFunction<void()> m_OnBlocked;
        float m_BlockedAfter;

        Vec3f m_From;
        Vec3f m_To;
        float m_SecondsBlocked = 0.0f;
        bool m_HasReportedBlocked = false;

        std::optional<Vec2f> m_GivenVelocity;
        bool m_HasWarnedAboutVelocity = false;
        bool m_HasArrived = false;
    };
}
