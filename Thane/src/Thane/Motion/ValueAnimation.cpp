#include "ValueAnimation.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Scene/Entity.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Seconds );
    Str( Delay   );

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
    std::optional<AnimateOptions> ValueAnimation::CheckOptions(AnimateOptions options, const char* name) {
        if (!CheckTime(options.Seconds.Value, Str::Seconds, name) || !CheckTime(options.Delay, Str::Delay, name))
            return std::nullopt;

        if (options.OnDone && !OwnedFunction<void()>(options.OnDone)) {
            LOG_ERR("[Motion] OnDone of %s can't be called, because the script that gives it is gone, so nothing is started. Let a script that stays give it\n", name);
            return std::nullopt;
        }

        if (options.Times < 1) {
            LOG_ERR("[Motion] Times of %s is %d, so nothing is started. It has to be 1 or more\n", name, options.Times);
            return std::nullopt;
        }

        if (options.Times == Forever && options.Seconds.Value == 0.0f) {
            LOG_ERR("[Motion] %s is given 0 seconds and goes on forever, so nothing is started. It needs a time above 0\n", name);
            return std::nullopt;
        }

        return options;
    }

    void ValueAnimation::ReportThatItCannotTurn() {
        LOG_ERR("[Motion] ShortestTurn is given to AnimateValue for a field that isn't an angle, so it is left out. It is for a float and for vectors of them\n");
    }

    ValueAnimation::ValueAnimation(const AnimateOptions& options, const Ref<ScriptOwner>& owner)
        : ListedTask(options.UsesAppTime, owner), m_Seconds(options.Seconds.Value), m_Delay(options.Delay), m_Ease(options.Ease), m_Times(options.Times),
          m_GoesBack(options.GoesBack), m_OnDone(options.OnDone), m_SecondsPassed(-(double)options.Delay) {}

    // One that was never given isn't lost
    bool ValueAnimation::HasLostFunction() const {
        return m_OnDone.HasLostOwner();
    }

    // Nobody, unless it changes where an entity is
    Entity ValueAnimation::GetMoved() const {
        return {};
    }

    // Of all of it, with the delay. One without an end gives that of the time it is in
    float ValueAnimation::GetProgress() const {
        if (!HasEnd())
            return m_SecondsPassed > 0.0 ? (float)(std::fmod(m_SecondsPassed, (double)m_Seconds) / m_Seconds) : 0.0f;

        const double all = m_Delay + GetSecondsOfAll();
        return all > 0.0 ? (float)std::min((m_Delay + m_SecondsPassed) / all, 1.0) : 1.0f;
    }

    float ValueAnimation::GetSecondsLeft() const {
        return HasEnd() ? (float)std::max(GetSecondsOfAll() - m_SecondsPassed, 0.0) : std::numeric_limits<float>::infinity();
    }

    // It begins and ends when it is time, so both are in order with the timers and other animations. In between it shows where it is at the end of the frame
    double ValueAnimation::GetPartOfFrame(float frameSeconds) const {
        if (frameSeconds <= 0.0f)
            return 0.0;

        if (m_HasBegun && !HasEnd())
            return 1.0;

        const double due = m_HasBegun ? GetSecondsOfAll() : 0.0;
        return std::min(1.0 + (due - m_SecondsPassed) / frameSeconds, 1.0);
    }

    void ValueAnimation::AddTime(float seconds) {
        m_SecondsPassed += seconds;
        m_HasRunThisFrame = false;
    }

    // One that can't begin ends without OnDone
    void ValueAnimation::BeginOnce() {
        if (!std::exchange(m_HasBegun, true) && !Begin())
            Stop();
    }

    void ValueAnimation::BeginWithoutDelay() {
        if (m_Delay == 0.0f)
            BeginOnce();
    }

    // When it has begun, the list asks again for the rest of the frame
    void ValueAnimation::RunWhenDue() {
        if (!m_HasBegun) {
            BeginOnce();
            return;
        }

        m_HasRunThisFrame = true;
        if (HasEnd() && m_SecondsPassed >= GetSecondsOfAll())
            Finish();
        else
            Show(GetPart());
    }

    // One without an end has no last value, so it stays where it is
    void ValueAnimation::RunToEnd() {
        if (HasEnd()) {
            m_SecondsPassed = GetSecondsOfAll();
            BeginOnce();
            if (IsRunning())
                Show(GetPartOfTime(m_Times - 1, 1.0f));
        }
        else if (!CanShow()) {
            Stop();
        }

        if (IsRunning())
            CallOnDone();

        LetGoOfFunctions();
    }

    // Once. When its last value finishes the sequence it is in, that calls it before the steps that follow
    void ValueAnimation::CallOnDone() {
        const OwnedFunction<void()> onDone = std::exchange(m_OnDone, OwnedFunction<void()>());
        onDone();
    }

    float ValueAnimation::GetPart() const {
        const double time = std::floor(m_SecondsPassed / m_Seconds);
        return GetPartOfTime(time, (float)(m_SecondsPassed / m_Seconds - time));
    }

    // Each time eases for itself, also on the way back
    float ValueAnimation::GetPartOfTime(double time, float part) const {
        const bool isOnWayBack = m_GoesBack && std::fmod(time, 2.0) == 1.0;
        const float eased = m_Ease.Apply(part);

        return isOnWayBack ? 1.0f - eased : eased;
    }

    // Showing it says who is gone, and ends it
    void AnimatedFunction::EndIfFunctionIsGone() {
        if (IsRunning() && !m_Function)
            Show(0.0f);
    }

    void AnimatedFunction::LetGoOfFunctions() {
        ValueAnimation::LetGoOfFunctions();
        m_Function = OwnedFunction<void(float)>();
    }

    void AnimatedFunction::Show(float part) {
        m_Function(part);
        if (!m_Function)
            Stop();
    }
}
