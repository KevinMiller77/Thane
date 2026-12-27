#pragma once

#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "TimeHandle.h"
#include "TimedTask.h"

namespace Thane {
    class TimedCall : public TimedTask {
    THANE_INTERNAL:
        TimedCall(float seconds, const OwnedFunction<void()>& function, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool IsDue() const { return m_SecondsLeft <= 0.0; }
        double GetPartOfFrame(float frameSeconds) const;

        void AddTime(float seconds) { m_SecondsLeft -= seconds; }
        void LetGoOfFunction() { m_Function = OwnedFunction<void()>(); }

    protected:
        void RunToEnd() override;

    private:
        float m_Seconds;
        double m_SecondsLeft;
        OwnedFunction<void()> m_Function;
    };

    class TimedCalls {
    public:
        TimedCalls() = default;
        ~TimedCalls() { StopAll(); }

        TimedCalls(const TimedCalls&) = delete;
        TimedCalls& operator=(const TimedCalls&) = delete;

    THANE_INTERNAL:
        TimeHandle After(float seconds, const OwnedFunction<void()>& function, const Ref<ScriptOwner>& owner = nullptr);
        void StopAll();

        void Update(float seconds);

    private:
        void RemoveEnded();

        std::vector<Ref<TimedCall>> m_Calls;
    };
}
