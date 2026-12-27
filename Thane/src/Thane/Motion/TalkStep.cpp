#include "TalkStep.h"

#include <Dialogue/Dialogues.h>

namespace Thane {
    void TalkStep::Begin(bool isFrameOver) {
        m_Talk = Dialogues::Start(m_Dialogue, m_Owner, m_Options, m_OnDone);
    }

    // It isn't over yet if it stops at answers, because nobody chooses for the player. If it waits at some already, it can't come to them any more
    void TalkStep::FinishNow(bool hasBegun) {
        if (!hasBegun)
            Begin(true);

        const bool isAtAnswers = !m_Talk.Skip() && m_Talk.IsRunning();
        if (isAtAnswers)
            m_Owner.OnAnswers();
    }
}
