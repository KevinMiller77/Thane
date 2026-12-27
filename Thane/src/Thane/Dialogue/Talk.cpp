#include "Talk.h"

#include "RunningTalk.h"

namespace Thane {
    // Remembers that somebody knows the name, so a misspelled one is found
    bool DialogueSent::Is(const std::string& name) const {
        const bool isSame = name == m_Name;
        m_WasAskedFor |= isSame;

        return isSame;
    }

    // Const like all that a Talk can do, because it is only a handle, and events have it as one
    bool Talk::NextLine() const {
        return m_Running && m_Running->NextLine();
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

    std::map<std::string, std::string> Talk::GetNotes() const {
        return IsRunning() ? m_Running->GetNotes() : std::map<std::string, std::string>();
    }
}
