#pragma once

#include <optional>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "TimeHandle.h"
#include "TimedTask.h"

namespace Thane {
    struct AfterOptions {
        bool UsesAppTime = false;
    };

    class TimedCall : public TimedTask {
    THANE_INTERNAL:
        TimedCall(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool UsesAppTime() const { return m_Options.UsesAppTime; }
        bool IsDue() const { return m_SecondsLeft <= 0.0; }
        double GetPartOfFrame(float frameSeconds) const;

        void AddTime(float seconds) { m_SecondsLeft -= seconds; }
        void LetGoOfFunction() { m_Function = OwnedFunction<void()>(); }

    protected:
        void RunToEnd() override;

    private:
        float m_Seconds;
        OwnedFunction<void()> m_Function;
        AfterOptions m_Options;

        double m_SecondsLeft;
    };

    class TimedCalls {
    public:
        TimedCalls() = default;
        ~TimedCalls() { StopAll(); }

        TimedCalls(const TimedCalls&) = delete;
        TimedCalls& operator=(const TimedCalls&) = delete;

    THANE_INTERNAL:
        TimeHandle After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options = {}, const Ref<ScriptOwner>& owner = nullptr);
        void StopAll();

        void Update(float seconds, float appSeconds) { Run(seconds, appSeconds); }
        void UpdateInPause(float appSeconds) { Run(std::nullopt, appSeconds); }

    private:
        void Run(std::optional<float> seconds, float appSeconds);
        void RemoveEnded();

        std::vector<Ref<TimedCall>> m_Calls;
    };
}
