#pragma once

#include <optional>
#include <vector>

#include <Core/Ref.h>

#include "TimeHandle.h"
#include "TimedTask.h"

namespace Thane {
    struct SpeedOptions {
        std::optional<float> Seconds;

        float EaseIn = 0.0f;
        float EaseOut = 0.0f;
    };

    class SpeedChange : public TimedTask {
    public:
        SpeedChange(float speed, const SpeedOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        float GetSpeed() const;
        void StartCounting() { m_IsCounting = true; }
        void AddTime(float ts);

    protected:
        void RunToEnd() override;

    private:
        float m_Speed;
        SpeedOptions m_Options;

        bool m_IsCounting = false;
        float m_SecondsPassed = 0.0f;
    };

    class SpeedChanges {
    public:
        SpeedChanges() = default;
        ~SpeedChanges() { StopAll(); }

        SpeedChanges(const SpeedChanges&) = delete;
        SpeedChanges& operator=(const SpeedChanges&) = delete;

        TimeHandle Add(float speed, const SpeedOptions& options, const Ref<ScriptOwner>& owner = nullptr);
        void StopAll();

        float GetSpeed() const;

        float BeginFrame();
        void EndFrame(float ts);

    private:
        std::vector<Ref<SpeedChange>> m_Changes;
    };
}
