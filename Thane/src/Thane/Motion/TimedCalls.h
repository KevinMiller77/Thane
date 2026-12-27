#pragma once

#include <limits>
#include <optional>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneCommon.h>
#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "TimeHandle.h"
#include "TimedTask.h"

namespace Thane {
    inline constexpr int Forever = std::numeric_limits<int>::max();

    struct AfterOptions {
        bool UsesAppTime = false;
    };

    struct EveryOptions {
        int Times = Forever;
        bool StartsAtOnce = false;
        bool UsesAppTime = false;
    };

    class TimedCall : public TimedTask {
    THANE_INTERNAL:
        TimedCall(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool BelongsTo(const Ref<ScriptOwner>& owner) const { return GetOwner() == owner; }
        bool UsesAppTime() const { return m_Options.UsesAppTime; }
        bool IsDue() const { return m_SecondsLeft <= 0.0; }
        double GetPartOfFrame(float frameSeconds) const;

        bool HasStartedInThisFrame() const;

        void AddTime(float seconds) { m_SecondsLeft -= seconds; }
        void RunWhenDue();

        void EndIfFunctionIsGone();
        void LetGoOfFunction() { m_Function = OwnedFunction<void()>(); }

    protected:
        void RunToEnd() override;

    private:
        void CallOnce();

        float m_Seconds;
        OwnedFunction<void()> m_Function;
        EveryOptions m_Options;

        double m_SecondsLeft;
        int m_TimesLeft;
        uint64 m_StartFrame;
    };

    class TimedCalls {
    public:
        TimedCalls() = default;
        ~TimedCalls() { StopAll(); }

        TimedCalls(const TimedCalls&) = delete;
        TimedCalls& operator=(const TimedCalls&) = delete;

    THANE_INTERNAL:
        TimeHandle After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options = {}, const Ref<ScriptOwner>& owner = nullptr);
        TimeHandle Every(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options = {}, const Ref<ScriptOwner>& owner = nullptr);
        void StopAll();

        size_t CountRunning(const Ref<ScriptOwner>& owner) const;

        void Update(float seconds, float appSeconds) { Run(seconds, appSeconds); }
        void UpdateInPause(float appSeconds) { Run(std::nullopt, appSeconds); }

    private:
        TimeHandle Add(const Ref<TimedCall>& call);

        void Run(std::optional<float> seconds, float appSeconds);
        void RemoveEnded();

        std::vector<Ref<TimedCall>> m_Calls;
    };
}
