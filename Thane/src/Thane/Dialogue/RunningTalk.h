#pragma once

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Dialogue/Dialogue.h>
#include <Dialogue/Talk.h>

namespace Thane {
    struct TalkFrame {
        const std::vector<DialogueStep>* Steps = nullptr;
        size_t Next = 0;
    };

    class RunningTalk : public std::enable_shared_from_this<RunningTalk> {
    public:
        explicit RunningTalk(const Dialogue& dialogue);

        void Update();
        bool NextLine();
        void Stop();
        void Forget() { m_HasEnded = true; }

        bool IsRunning() const { return !m_HasEnded; }
        const TalkLine& GetLine() const { return m_Line; }
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }

    private:
        const DialogueStep* FindNextStep();
        void RunNext();
        void Say(const DialogueStep& step);
        void End(bool wasStopped);

        std::string m_Name;
        std::deque<Dialogue::Part> m_Parts;
        std::map<std::string, std::string> m_Notes;

        std::vector<TalkFrame> m_Frames;
        TalkLine m_Line;

        bool m_HasStarted = false;
        bool m_IsWaiting = false;
        bool m_HasSaid = false;
        bool m_HasEnded = false;
    };
}
