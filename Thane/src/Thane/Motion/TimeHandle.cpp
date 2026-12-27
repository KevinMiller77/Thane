#include "TimeHandle.h"

#include "TimedTask.h"

namespace Thane {
    void TimeHandle::Stop() {
        if (IsRunning())
            m_Task->Stop();
    }

    // Finishing can run the game's own code, and that may put something else into this handle
    void TimeHandle::Finish() {
        if (const Ref<TimedTask> task = m_Task)
            task->Finish();
    }

    bool TimeHandle::IsRunning() const {
        return m_Task && m_Task->IsRunning();
    }

    // Stays where it was when it ended, so a bar that shows it stays full
    float TimeHandle::GetProgress() const {
        return m_Task ? m_Task->GetProgress() : 0.0f;
    }

    float TimeHandle::GetSecondsLeft() const {
        return IsRunning() ? m_Task->GetSecondsLeft() : 0.0f;
    }
}
