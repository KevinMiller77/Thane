#include "TimedCalls.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <tuple>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( After );

    namespace {
        struct DueCall {
            double PartOfFrame;
            size_t Order;

            Ref<TimedCall> Call;

            bool operator>(const DueCall& other) const { return std::tie(PartOfFrame, Order) > std::tie(other.PartOfFrame, other.Order); }
        };
    }

    TimedCall::TimedCall(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options, const Ref<ScriptOwner>& owner)
        : TimedTask(owner), m_Seconds(seconds), m_Function(function), m_Options(options), m_SecondsLeft(seconds) {}

    float TimedCall::GetProgress() const {
        return m_Seconds > 0.0f ? 1.0f - GetSecondsLeft() / m_Seconds : 1.0f;
    }

    float TimedCall::GetSecondsLeft() const {
        return std::max((float)m_SecondsLeft, 0.0f);
    }

    // When in this frame it is due, from 0 to 1. Scenes and the app have frames of different lengths, and this fits both
    double TimedCall::GetPartOfFrame(float frameSeconds) const {
        return frameSeconds > 0.0f ? 1.0 + m_SecondsLeft / frameSeconds : 0.0;
    }

    void TimedCall::RunToEnd() {
        m_SecondsLeft = 0.0;
        m_Function();
        LetGoOfFunction();
    }

    static bool CanCall(const OwnedFunction<void()>& function, const char* name) {
        if (function)
            return true;

        LOG_ERR("[Motion] The function of %s can't be called, so nothing is started. Either there is none, or the script that gave it is gone\n", name);
        return false;
    }

    TimeHandle TimedCalls::After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options, const Ref<ScriptOwner>& owner) {
        if (!CanCall(function, Str::After))
            return {};

        if (!std::isfinite(seconds)) {
            LOG_ERR("[Motion] After is given %.2f seconds, so it is never called\n", seconds);
            return {};
        }

        if (seconds < 0.0f)
            LOG_ERR("[Motion] After is given %.2f seconds. A time can't be negative, so it is taken as 0\n", seconds);

        m_Calls.push_back(CreateRef<TimedCall>(std::max(seconds, 0.0f), function, options, owner));
        return TimeHandle(m_Calls.back());
    }

    // A kept handle keeps the call. Its function goes here, with all that it has captured
    void TimedCalls::StopAll() {
        for (const Ref<TimedCall>& call : std::exchange(m_Calls, {})) {
            call->Stop();
            call->LetGoOfFunction();
        }
    }

    // Out of the list first, because what a function has captured can start something when it goes
    void TimedCalls::RemoveEnded() {
        std::vector<Ref<TimedCall>> ended;
        std::erase_if(m_Calls, [&](const Ref<TimedCall>& call) {
            if (call->IsRunning())
                return false;

            ended.push_back(call);
            return true;
        });

        for (const Ref<TimedCall>& call : ended)
            call->LetGoOfFunction();
    }

    // What the functions start isn't looked at before the next frame
    void TimedCalls::Run(std::optional<float> seconds, float appSeconds) {
        RemoveEnded();

        std::priority_queue<DueCall, std::vector<DueCall>, std::greater<>> due;
        for (size_t i = 0; i < m_Calls.size(); i++) {
            const Ref<TimedCall>& call = m_Calls[i];
            const std::optional<float> frameSeconds = call->UsesAppTime() ? appSeconds : seconds;
            if (!frameSeconds)
                continue;

            call->AddTime(*frameSeconds);
            if (call->IsDue())
                due.push({ call->GetPartOfFrame(*frameSeconds), i, call });
        }

        while (!due.empty()) {
            const Ref<TimedCall> call = due.top().Call;
            due.pop();
            call->Finish();
        }

        RemoveEnded();
    }
}
