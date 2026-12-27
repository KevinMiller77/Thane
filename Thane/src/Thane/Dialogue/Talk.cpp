#include "Talk.h"

#include "RunningTalk.h"

namespace Thane {
    // Remembers that somebody knows the name, so a misspelled one is found
    bool DialogueSent::Is(const std::string& name) const {
        const bool isSame = name == m_Name;
        m_WasAskedFor |= isSame;

        return isSame;
    }

    // Ends the wait of this message, and never that of a later one. False if it doesn't wait or is done already
    bool DialogueSent::Done() const {
        return Talk.EndWaitOfMessage(m_Number);
    }

    bool Talk::EndWaitOfMessage(int number) const {
        return m_Running && m_Running->EndWaitOfMessage(number);
    }

    // For who can be called while a scene is taken apart
    void Talk::StopWithNextUpdate() const {
        if (m_Running)
            m_Running->StopWithNextUpdate();
    }

    // Const like all that a Talk can do, because it is only a handle, and events have it as one
    bool Talk::NextLine() const {
        return m_Running && m_Running->NextLine();
    }

    // One of those that GetAnswers gives, counted from 0
    bool Talk::Pick(int number) const {
        return m_Running && m_Running->Pick(number);
    }

    // On to the next answers or the end. What happens on the way counts, but the lines aren't shown
    bool Talk::Skip() const {
        return m_Running && m_Running->Skip();
    }

    // Listeners can put something else into this handle
    void Talk::Stop() const {
        if (const Ref<RunningTalk> running = m_Running)
            running->Stop();
    }

    bool Talk::IsRunning() const {
        return m_Running && m_Running->IsRunning();
    }

    TalkLine Talk::GetLine() const {
        return IsRunning() ? m_Running->GetLine() : TalkLine();
    }

    std::vector<TalkAnswer> Talk::GetAnswers() const {
        return IsRunning() ? m_Running->GetAnswers() : std::vector<TalkAnswer>();
    }

    // 0 if it doesn't go on by itself
    float Talk::GetSecondsLeft() const {
        return IsRunning() ? m_Running->GetSecondsLeft() : 0.0f;
    }

    // For the option At, also after a save. Empty if it is over
    TalkPlace Talk::GetPlace() const {
        return IsRunning() ? m_Running->GetPlace() : TalkPlace();
    }

    std::map<std::string, std::string> Talk::GetNotes() const {
        return IsRunning() ? m_Running->GetNotes() : std::map<std::string, std::string>();
    }
}
