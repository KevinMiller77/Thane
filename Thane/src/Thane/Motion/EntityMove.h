#pragma once

#include <functional>
#include <optional>

#include <Math/Math.h>
#include <Scene/Entity.h>
#include <Scene/OwnedFunction.h>

#include "ListedTask.h"

namespace Thane {
    class EntityMove : public ListedTask {
    public:
        EntityMove(const Entity& entity, const std::function<void()>& onDone, const Ref<ScriptOwner>& owner);

        const Entity& GetEntity() const { return m_Entity; }
        bool CanStart() const;

        void BeginStep(float dt);
        void EndStep();
        void Stop() override;

        void AddTime(float seconds) override {}
        bool IsDue() const override { return false; }
        double GetPartOfFrame(float frameSeconds) const override { return 0.0; }
        void RunWhenDue() override {}
        void LetGoOfFunctions() override;

    protected:
        virtual const char* GetName() const = 0;

        virtual Vec3f FindNextPlace(const Vec3f& place, float dt) = 0;
        virtual bool IsThere(const Vec3f& place) const = 0;
        virtual Vec3f GetGoal(const Vec3f& place) const = 0;
        virtual void NoteStep(const Vec3f& place) {}

        void RunToEnd() override;

        bool IsIn2D() const;
        Vec3f GetWay(const Vec3f& from, const Vec3f& to) const;
        Vec3f GetPlace() const;

    private:
        void GoTo(const Vec3f& place, float dt);
        void StandStill();

        Entity m_Entity;
        OwnedFunction<void()> m_OnDone;

        std::optional<Vec2f> m_GivenVelocity;
        bool m_HasArrived = false;
    };
}
