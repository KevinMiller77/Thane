#include "SequenceStep.h"

namespace Thane {
    // Done before it is called, so when the function finishes the sequence it isn't called once more
    void DoStep::Begin(bool isFrameOver) {
        m_IsDone = true;
        m_Function();
    }
}
