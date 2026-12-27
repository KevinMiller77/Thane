#include "ListedTask.h"

#include <Core/AppFrame.h>
#include <Scene/NativeScript.h>
#include <Scene/Scene.h>

namespace Thane {
    ListedTask::ListedTask(bool usesAppTime, const Ref<ScriptOwner>& owner)
        : TimedTask(owner), m_UsesAppTime(usesAppTime), m_FrameOfStart(AppFrame::GetNumber()), m_StartedBeforeUpdates(AppFrame::IsBeforeUpdates()) {}

    bool ListedTask::IgnoresSceneSpeed() const {
        if (m_UsesAppTime || !GetOwner() || !GetOwner()->IsThere())
            return m_UsesAppTime;

        return EntitySpeeds::WillIgnoreSceneSpeed(GetOwner()->Script->GetEntity());
    }

    // None in a pause. What a script has started also follows the speed of its entity.
    // What the function of another task has captured can have removed that entity when it was let go
    std::optional<float> ListedTask::GetFrameSeconds(std::optional<float> seconds, float appSeconds) const {
        if (m_UsesAppTime)
            return appSeconds;
        if (!seconds || !GetOwner() || !GetOwner()->IsThere())
            return seconds;

        const NativeScript& script = *GetOwner()->Script;
        return appSeconds * script.GetScene()->GetEntitySpeeds().Get(script.GetEntity());
    }

    // The time of this frame had passed before the task started, so it doesn't count for it
    bool ListedTask::HasStartedInThisFrame() const {
        return m_FrameOfStart != 0 && m_FrameOfStart == AppFrame::GetNumber();
    }
}
