#include "SequenceStep.h"

#include <utility>

namespace Thane {
    // Done before it is called, so when the function finishes the sequence it isn't called once more
    void DoStep::Begin(bool isFrameOver) {
        m_IsDone = true;
        m_Function();
    }

    void UntilStep::Begin(bool isFrameOver) {
        m_WasAskedThisFrame = !isFrameOver;
        m_IsDone = m_IsTrue();
    }

    // Asked at once when its turn comes, and after that once at the end of each frame
    void UntilStep::Advance(double seconds, bool isFrameOver) {
        if (isFrameOver && !std::exchange(m_WasAskedThisFrame, false))
            m_IsDone = m_IsTrue();
    }

    // Only from here on, so an event that came earlier doesn't count
    void UntilEventStep::Begin(bool isFrameOver) {
        m_WasHeard = false;
        m_Listener = m_Listen([this] { m_WasHeard = true; });
    }
}
