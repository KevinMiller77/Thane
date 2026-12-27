#include "RunningTalk.h"

#include <algorithm>
#include <utility>

#include <Dialogue/DialogueStep.h>
#include <Events/Events.h>

#include "DialogueWords.h"

namespace Thane {
    // With its own copy of the parts, because a change of the dialogue counts for the next talk
    RunningTalk::RunningTalk(const Dialogue& dialogue)
        : m_Name(dialogue.GetCodeNameOrID()), m_Parts(dialogue.GetParts()), m_Notes(dialogue.GetNotes()) {
        const auto start = std::find_if(m_Parts.begin(), m_Parts.end(), [](const Dialogue::Part& part) { return part.Name == Str::Start; });
        if (start != m_Parts.end())
            m_Frames.push_back({ &start->Steps.GetAll() });
    }

    // Until it waits. A NextLine from a listener counts in the next frame
    void RunningTalk::Update() {
        if (IsRunning() && !m_HasStarted) {
            m_HasStarted = true;
            Events::Send(DialogueStarted { Talk(shared_from_this()) });
        }

        m_HasSaid = false;
        while (IsRunning() && !m_IsWaiting && !m_HasSaid)
            RunNext();
    }

    // Null at the end of the talk
    const DialogueStep* RunningTalk::FindNextStep() {
        while (!m_Frames.empty()) {
            TalkFrame& frame = m_Frames.back();
            if (frame.Next < frame.Steps->size())
                return &(*frame.Steps)[frame.Next++];

            m_Frames.pop_back();
        }

        return nullptr;
    }

    void RunningTalk::RunNext() {
        const DialogueStep* step = FindNextStep();
        if (!step || step->Ends)
            End(false);
        else if (step->Say)
            Say(*step);
    }

    void RunningTalk::Say(const DialogueStep& step) {
        m_Line = { *step.Say, step.By, step.Notes };
        m_IsWaiting = true;
        m_HasSaid = true;
        Events::Send(DialogueSaid { Talk(shared_from_this()), m_Line });
    }

    bool RunningTalk::NextLine() {
        return IsRunning() && std::exchange(m_IsWaiting, false);
    }

    void RunningTalk::Stop() {
        if (IsRunning())
            End(true);
    }

    void RunningTalk::End(bool wasStopped) {
        m_HasEnded = true;
        if (m_HasStarted)
            Events::Send(DialogueEnded { Talk(shared_from_this()), wasStopped });
    }
}
