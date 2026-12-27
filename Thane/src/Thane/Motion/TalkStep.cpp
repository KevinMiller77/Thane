#include "TalkStep.h"

#include <Dialogue/Dialogues.h>

namespace Thane {
    void TalkStep::Begin(bool isFrameOver) {
        m_Talk = Dialogues::Start(m_Dialogue, m_Owner, m_Options, m_OnDone);
    }
}
