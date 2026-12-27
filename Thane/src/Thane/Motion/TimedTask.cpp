#include "TimedTask.h"

namespace Thane {
    // What runs in it can stop it, but not finish it once more
    void TimedTask::Finish() {
        if (m_IsFinishing || !IsRunning())
            return;

        m_IsFinishing = true;
        FinishRest();
    }

    // Something in it can outlast this, such as the answers of a talk. Then it is still finishing
    void TimedTask::FinishRest() {
        RunToEnd();
        if (!OutlastsFinish())
            Stop();
    }
}
