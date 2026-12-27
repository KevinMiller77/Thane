#include "SpeedChanges.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Seconds );
    Str( EaseIn  );
    Str( EaseOut );

    static float ReplaceNegative(float seconds, const char* option) {
        if (seconds >= 0.0f)
            return seconds;

        LOG_ERR("[Motion] %s of a ChangeSpeed is %.2f. A time can't be negative, so it is taken as 0\n", option, seconds);
        return 0.0f;
    }

    // Both ways are within Seconds. If they are too long for that, they get shorter together
    static SpeedOptions MakeUsable(SpeedOptions options) {
        options.EaseIn = ReplaceNegative(options.EaseIn, Str::EaseIn);
        options.EaseOut = ReplaceNegative(options.EaseOut, Str::EaseOut);

        if (!options.Seconds) {
            if (options.EaseOut > 0.0f)
                LOG_WRN("[Motion] A ChangeSpeed has EaseOut but no Seconds, so nobody knows when to begin with it, and it isn't used\n");

            return options;
        }

        options.Seconds = ReplaceNegative(*options.Seconds, Str::Seconds);
        const float bothWays = options.EaseIn + options.EaseOut;
        if (bothWays > *options.Seconds) {
            options.EaseIn *= *options.Seconds / bothWays;
            options.EaseOut *= *options.Seconds / bothWays;
        }

        return options;
    }

    SpeedChange::SpeedChange(float speed, const SpeedOptions& options, const Ref<ScriptOwner>& owner)
        : TimedTask(owner), m_Speed(speed), m_Options(MakeUsable(options)) {}

    void SpeedChange::RunToEnd() {
        if (m_Options.Seconds)
            m_SecondsPassed = *m_Options.Seconds;
    }

    float SpeedChange::GetProgress() const {
        if (!m_Options.Seconds)
            return 0.0f;

        return *m_Options.Seconds > 0.0f ? m_SecondsPassed / *m_Options.Seconds : 1.0f;
    }

    float SpeedChange::GetSecondsLeft() const {
        return m_Options.Seconds ? *m_Options.Seconds - m_SecondsPassed : std::numeric_limits<float>::infinity();
    }

    float SpeedChange::GetSpeed() const {
        float part = 1.0f;
        if (m_SecondsPassed < m_Options.EaseIn)
            part = m_SecondsPassed / m_Options.EaseIn;
        else if (GetSecondsLeft() < m_Options.EaseOut)
            part = GetSecondsLeft() / m_Options.EaseOut;

        return std::lerp(1.0f, m_Speed, part);
    }

    void SpeedChange::AddTime(float ts) {
        if (!m_IsCounting)
            return;

        m_SecondsPassed += ts;
        if (m_Options.Seconds && m_SecondsPassed >= *m_Options.Seconds)
            Finish();
    }

    TimeHandle SpeedChanges::Add(float speed, const SpeedOptions& options, const Ref<ScriptOwner>& owner) {
        if (!std::isfinite(speed) || speed < 0.0f) {
            LOG_ERR("[Motion] A scene can't have the speed %.2f, so it stays as it is. Time doesn't run backwards, and at 0 it stands still\n", speed);
            return {};
        }

        for (const auto& [option, seconds] : { std::pair(Str::Seconds, options.Seconds.value_or(0.0f)), std::pair(Str::EaseIn, options.EaseIn), std::pair(Str::EaseOut, options.EaseOut) }) {
            if (std::isfinite(seconds))
                continue;

            LOG_ERR("[Motion] %s of a ChangeSpeed is %.2f, so the speed stays as it is. For one without an end, leave Seconds out\n", option, seconds);
            return {};
        }

        const Ref<SpeedChange> change = CreateRef<SpeedChange>(speed, options, owner);
        if (change->GetSecondsLeft() <= 0.0f)
            change->Finish();
        else
            m_Changes.push_back(change);

        return TimeHandle(change);
    }

    void SpeedChanges::StopAll() {
        for (const Ref<SpeedChange>& change : m_Changes)
            change->Stop();

        m_Changes.clear();
    }

    float SpeedChanges::GetSpeed() const {
        float speed = 1.0f;
        for (const Ref<SpeedChange>& change : m_Changes) {
            if (change->IsRunning())
                speed *= change->GetSpeed();
        }

        return speed;
    }

    // One that comes later in the frame counts from the next one, so a freeze is never too short
    float SpeedChanges::BeginFrame() {
        std::erase_if(m_Changes, [](const Ref<SpeedChange>& change) { return !change->IsRunning(); });
        for (const Ref<SpeedChange>& change : m_Changes)
            change->StartCounting();

        return GetSpeed();
    }

    void SpeedChanges::EndFrame(float ts) {
        for (const Ref<SpeedChange>& change : m_Changes) {
            if (change->IsRunning())
                change->AddTime(ts);
        }
    }
}
