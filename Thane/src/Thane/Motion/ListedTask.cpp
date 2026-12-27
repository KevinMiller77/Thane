#include "ListedTask.h"

#include <Core/AppFrame.h>

namespace Thane {
    ListedTask::ListedTask(bool usesAppTime, const Ref<ScriptOwner>& owner)
        : TimedTask(owner), m_UsesAppTime(usesAppTime), m_StartFrame(AppFrame::GetNumber()), m_StartedBeforeUpdates(AppFrame::IsBeforeUpdates()) {}

    // The time of this frame had passed before the task started, so it doesn't count for it
    bool ListedTask::HasStartedInThisFrame() const {
        return m_StartFrame != 0 && m_StartFrame == AppFrame::GetNumber();
    }
}
