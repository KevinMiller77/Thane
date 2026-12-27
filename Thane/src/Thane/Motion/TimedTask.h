#pragma once

#include <Core/Ref.h>
#include <Scene/ScriptOwners.h>

namespace Thane {
    class TimedTask {
    public:
        explicit TimedTask(const Ref<ScriptOwner>& owner) : m_Owner(owner) {}
        virtual ~TimedTask() = default;

        virtual void Stop() { m_IsOver = true; }
        void Finish();

        bool IsRunning() const { return !m_IsOver && (!m_Owner || m_Owner->IsThere()); }
        virtual float GetProgress() const = 0;
        virtual float GetSecondsLeft() const = 0;

    protected:
        virtual void RunToEnd() = 0;
        virtual bool OutlastsFinish() const { return false; }

        bool IsFinishing() const { return m_IsFinishing; }
        void FinishRest();
        void GoOnUnfinished() { m_IsFinishing = false; }

        const Ref<ScriptOwner>& GetOwner() const { return m_Owner; }

    private:
        Ref<ScriptOwner> m_Owner;

        bool m_IsFinishing = false;
        bool m_IsOver = false;
    };
}
