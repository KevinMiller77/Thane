#pragma once

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

namespace Thane {
    class TimedTask;

    class TimeHandle {
    public:
        TimeHandle() = default;

        void Stop();
        void Finish();

        bool IsRunning() const;
        float GetProgress() const;
        float GetSecondsLeft() const;

    THANE_INTERNAL:
        explicit TimeHandle(const Ref<TimedTask>& task) : m_Task(task) {}

    private:
        Ref<TimedTask> m_Task;
    };
}
