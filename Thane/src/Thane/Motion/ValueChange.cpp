#include "ValueChange.h"

#include <algorithm>
#include <cmath>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    static bool CheckTime(float& seconds, const char* option, const char* name) {
        if (!std::isfinite(seconds)) {
            LOG_ERR("[Motion] %s of %s is %.2f, so nothing is started\n", option, name, seconds);
            return false;
        }

        if (seconds < 0.0f)
            LOG_ERR("[Motion] %s of %s is %.2f. A time can't be negative, so it is taken as 0\n", option, name, seconds);

        seconds = std::max(seconds, 0.0f);
        return true;
    }

    // Gives them back as they are used, or nothing if they can't be
    std::optional<AnimateOptions> ValueChange::CheckOptions(AnimateOptions options, const char* name) {
        if (!CheckTime(options.Seconds.Value, "Seconds", name))
            return std::nullopt;

        if (options.OnDone && !OwnedFunction<void()>(options.OnDone)) {
            LOG_ERR("[Motion] OnDone of %s can't be called, because the script that gives it is gone, so nothing is started. Let a script that stays give it\n", name);
            return std::nullopt;
        }

        return options;
    }

    ValueChange::ValueChange(const AnimateOptions& options, const Ref<ScriptOwner>& owner)
        : ListedTask(options.UsesAppTime, owner), m_Seconds(options.Seconds.Value), m_Ease(options.Ease), m_OnDone(options.OnDone) {}

    float ValueChange::GetProgress() const {
        return m_Seconds > 0.0f ? (float)std::min(m_SecondsPassed / m_Seconds, 1.0) : 1.0f;
    }

    float ValueChange::GetSecondsLeft() const {
        return (float)std::max(m_Seconds - m_SecondsPassed, 0.0);
    }

    // It ends when its time is over, so what OnDone starts is in order with the timers. Before that it shows where it is at the end of the frame
    double ValueChange::GetPartOfFrame(float frameSeconds) const {
        return frameSeconds > 0.0f ? std::min(1.0 + (m_Seconds - m_SecondsPassed) / frameSeconds, 1.0) : 0.0;
    }

    void ValueChange::AddTime(float seconds) {
        m_SecondsPassed += seconds;
        m_HasRunThisFrame = false;
    }

    void ValueChange::RunWhenDue() {
        m_HasRunThisFrame = true;
        if (m_SecondsPassed >= m_Seconds)
            Finish();
        else
            Show(m_Ease.Apply(GetProgress()));
    }

    void ValueChange::RunToEnd() {
        m_SecondsPassed = m_Seconds;
        Show(1.0f);
        if (IsRunning())
            m_OnDone();

        LetGoOfFunctions();
    }

    // Showing it says who is gone, and ends it
    void AnimatedFunction::EndIfFunctionIsGone() {
        if (IsRunning() && !m_Function)
            Show(0.0f);
    }

    void AnimatedFunction::LetGoOfFunctions() {
        ValueChange::LetGoOfFunctions();
        m_Function = OwnedFunction<void(float)>();
    }

    void AnimatedFunction::Show(float part) {
        m_Function(part);
        if (!m_Function)
            Stop();
    }
}
