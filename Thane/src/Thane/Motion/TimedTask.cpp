#include "TimedTask.h"

namespace Thane {
    // What runs in it can stop it, but not finish it once more
    void TimedTask::Finish() {
        if (m_IsFinishing || !IsRunning())
            return;

        m_IsFinishing = true;
        RunToEnd();
        Stop();
    }
}
