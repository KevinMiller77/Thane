#include "RunningTalk.h"

#include <algorithm>
#include <utility>

#include <Dialogue/DialogueStep.h>
#include <Events/Events.h>

#include "DialogueWords.h"

namespace Thane {
    // With its own copy of the parts, because a change of the dialogue counts for the next talk
    RunningTalk::RunningTalk(const Dialogue& dialogue, const TalkOwner& owner, const TalkOptions& options)
        : m_Name(dialogue.GetCodeNameOrID()), m_Parts(dialogue.GetParts()), m_Notes(dialogue.GetNotes()), m_Owner(owner), m_Speakers(options.Speakers), m_OnDone(options.OnDone) {
        const auto start = std::find_if(m_Parts.begin(), m_Parts.end(), [](const Dialogue::Part& part) { return part.Name == Str::Start; });
        if (start != m_Parts.end())
            m_Frames.push_back({ &start->Steps.GetAll() });
    }

    bool RunningTalk::IsOwnerThere() const {
        const bool isScriptGone = m_Owner.Script && !m_Owner.Script->IsThere();
        return !m_IsOwnerGone && !isScriptGone;
    }

    // Without the speaker's entity if it was removed since the line was said
    TalkLine RunningTalk::GetLine() const {
        TalkLine line = m_Line;
        if (!line.SpeakerEntity.IsValid())
            line.SpeakerEntity = {};

        return line;
    }

    // Only noted, because this can be called while the scene is taken apart. DialogueEnded comes with the next update
    void RunningTalk::NoteOwnerGone(const void* owner) {
        if (m_Owner.Object == owner)
            m_IsOwnerGone = true;
    }

    void RunningTalk::ForgetEntitiesOf(const Scene& scene) {
        std::erase_if(m_Speakers,[&](const auto& speaker) { return speaker.second.GetScene() == &scene; });
        if (m_Line.SpeakerEntity.GetScene() == &scene)
            m_Line.SpeakerEntity = {};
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

        if (!m_HasEnded && !IsRunning())
            End(true);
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
        const auto speaker = m_Speakers.find(step.By);
        const bool hasEntity = speaker != m_Speakers.end() && speaker->second.IsValid();

        m_Line = { *step.Say, step.By, hasEntity ? speaker->second : Entity(), step.Notes };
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

    // When the game closes. Nobody hears of it any more
    void RunningTalk::Forget() {
        m_HasEnded = true;
        m_OnDone = nullptr;
    }

    // The function can hold what holds this talk, so it is let go. Who hears the end can remove the owner
    void RunningTalk::End(bool wasStopped) {
        m_HasEnded = true;
        const OwnedFunction<void()> onDone = std::exchange(m_OnDone, nullptr);

        if (m_HasStarted)
            Events::Send(DialogueEnded { Talk(shared_from_this()), wasStopped });
        if (!wasStopped && IsOwnerThere())
            onDone();
    }
}
