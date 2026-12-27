#include "TimedCalls.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <tuple>
#include <utility>

#include <Core/AppFrame.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( After );
    Str( Every );

    namespace {
        constexpr float s_ShortestSeconds = 0.0001f;

        struct DueCall {
            double PartOfFrame;
            size_t Order;

            Ref<TimedCall> Call;
            float FrameSeconds;

            bool operator>(const DueCall& other) const { return std::tie(PartOfFrame, Order) > std::tie(other.PartOfFrame, other.Order); }
        };
    }

    TimedCall::TimedCall(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner)
        : TimedTask(owner), m_Seconds(seconds), m_Function(function), m_Options(options), m_SecondsLeft(options.StartsAtOnce ? 0.0f : seconds), m_TimesLeft(options.Times), m_StartFrame(AppFrame::GetNumber()) {}

    // Until the next time it calls. How often it still does isn't in it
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

    // The time of this frame had passed before the call started, so it doesn't count for it
    bool TimedCall::HasStartedInThisFrame() const {
        return m_StartFrame != 0 && m_StartFrame == AppFrame::GetNumber();
    }

    // Otherwise a long one would look as if it runs until its time is over. Calling the function says who is gone
    void TimedCall::EndIfFunctionIsGone() {
        if (!IsRunning() || m_Function)
            return;

        m_Function();
        Stop();
    }

    void TimedCall::CallOnce() {
        if (m_TimesLeft != Forever)
            m_TimesLeft--;

        m_Function();
    }

    // The next one counts from when this one should have been, so it never drifts
    void TimedCall::RunWhenDue() {
        if (m_TimesLeft == 1) {
            Finish();
            return;
        }

        m_SecondsLeft += m_Seconds;
        CallOnce();
        if (!m_Function)
            Stop();
    }

    // All that is left is called now, as if the time had passed. One without an end just ends
    void TimedCall::RunToEnd() {
        if (m_TimesLeft != Forever) {
            m_SecondsLeft = 0.0;
            while (m_TimesLeft > 0 && IsRunning())
                CallOnce();
        }

        LetGoOfFunction();
    }

    static bool CanCall(const OwnedFunction<void()>& function, const char* name) {
        if (function)
            return true;

        LOG_ERR("[Motion] The function of %s can't be called, so nothing is started. Either there is none, or the script that gave it is gone\n", name);
        return false;
    }

    TimedCalls::~TimedCalls() {
        StopAll();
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

        const EveryOptions once { .Times = 1, .UsesAppTime = options.UsesAppTime };
        return Add(CreateRef<TimedCall>(std::max(seconds, 0.0f), function, once, owner));
    }

    TimeHandle TimedCalls::Every(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner) {
        if (!CanCall(function, Str::Every))
            return {};

        if (!std::isfinite(seconds) || seconds < s_ShortestSeconds) {
            LOG_ERR("[Motion] Every is given %g seconds, so it never calls. It needs at least %g. For each frame there is OnUpdate\n", seconds, s_ShortestSeconds);
            return {};
        }

        if (options.Times < 1) {
            LOG_ERR("[Motion] Times of an Every is %d, so it never calls. It has to be 1 or more, and without an end leave it out\n", options.Times);
            return {};
        }

        return Add(CreateRef<TimedCall>(seconds, function, options, owner));
    }

    TimeHandle TimedCalls::Add(const Ref<TimedCall>& call) {
        m_Calls.push_back(call);
        return TimeHandle(call);
    }

    // A kept handle keeps the call. Its function goes here, with all that it has captured
    void TimedCalls::StopAll() {
        for (const Ref<TimedCall>& call : std::exchange(m_Calls, {})) {
            call->Stop();
            call->LetGoOfFunction();
        }
    }

    size_t TimedCalls::CountRunning(const Ref<ScriptOwner>& owner) const {
        return std::count_if(m_Calls.begin(), m_Calls.end(), [&](const Ref<TimedCall>& call) { return call->BelongsTo(owner) && call->IsRunning(); });
    }

    // Out of the list first, because what a function has captured can start something when it goes
    void TimedCalls::RemoveEnded() {
        std::vector<Ref<TimedCall>> ended;
        std::erase_if(m_Calls, [&](const Ref<TimedCall>& call) {
            call->EndIfFunctionIsGone();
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
            if (!frameSeconds || call->HasStartedInThisFrame())
                continue;

            call->AddTime(*frameSeconds);
            if (call->IsDue())
                due.push({ call->GetPartOfFrame(*frameSeconds), i, call, *frameSeconds });
        }

        while (!due.empty()) {
            const DueCall next = due.top();
            due.pop();
            if (!next.Call->IsRunning())
                continue;

            next.Call->RunWhenDue();
            if (next.Call->IsRunning() && next.Call->IsDue())
                due.push({ next.Call->GetPartOfFrame(next.FrameSeconds), next.Order, next.Call, next.FrameSeconds });
        }

        RemoveEnded();
    }
}
