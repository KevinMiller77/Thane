#include "SequenceStep.h"

#include <algorithm>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Events/Events.h>
#include <Scene/Scene.h>
#include <Utils/Logging.h>

#include "EntityMoves.h"

namespace Thane {
    LogStr( NoEntity, "an entity" );

    // Asked before each step. When it reaches one that wasn't there at the last look, the steps before have added it
    bool AddedSteps::NeverEnd(size_t step, size_t count) {
        if (step < m_CountAtLastLook)
            return false;

        m_CountAtLastLook = count;
        if (m_Looks++ < Events::MaxDepth)
            return false;

        LOG_ERR("[Motion] A step of a sequence added the next one %d times in a row without any time in between, so this probably never ends, and the sequence is stopped. For steps that come again there is Repeat\n", Events::MaxDepth);
        return true;
    }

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

    // It stops listening too, or an event before its next turn would count
    void UntilEventStep::Reset() {
        m_Listener.Stop();
        m_WasHeard = m_WasHeardBeforeFrame = false;
    }

    // Only from here on, so an event that came earlier doesn't count
    void UntilEventStep::Begin(bool isFrameOver) {
        m_Listener = m_Listen([this] { m_WasHeard = true; });
    }

    // Once, because with Repeat its turn can come in each frame
    bool AnimationStep::WarnsThatItIsGone(const ValueAnimation& animation) {
        if (!animation.IsGone())
            return false;

        if (!std::exchange(m_HasWarned, true))
            LOG_WRN("[Motion] %s can't change %s, because it isn't there, so the sequence goes on without this step\n", m_Name, m_Target.c_str());

        return true;
    }

    // Another animation can have taken the field over, and then nothing is left of it
    double AnimationStep::GetSecondsLeft() const {
        if (!m_Running)
            return m_Pattern->GetSecondsLeft();

        return m_Running->IsRunning() ? m_Running->GetSecondsLeft() : 0.0;
    }

    // If something else ended it during this frame, it isn't known when, so the frame is over with it
    double AnimationStep::GetSecondsUntilDue() const {
        if (HasEnded())
            return m_HadEndedBeforeFrame ? 0.0 : Unknown;

        return m_Running->GetSecondsUntilDue();
    }

    void AnimationStep::Reset() {
        LetGo();
        m_Running = nullptr;
        m_HadEndedBeforeFrame = false;
    }

    // A copy each time, because with Repeat its turn comes again
    void AnimationStep::Begin(bool isFrameOver) {
        if (WarnsThatItIsGone(*m_Pattern) || !m_Pattern->CanStart())
            return;

        m_Running = m_Pattern->Copy();
        m_Running->BeginWithoutDelay();
    }

    // Its function can stop the sequence, which lets go of the animation while it runs
    void AnimationStep::Advance(double seconds, bool isFrameOver) {
        const Ref<ValueAnimation> running = m_Running;
        if (!running->IsRunning())
            return;

        if (WarnsThatItIsGone(*running)) {
            running->Stop();
            return;
        }

        if (seconds >= running->GetSecondsLeft()) {
            running->Finish();
            return;
        }

        running->AddTime((float)seconds);
        if (running->IsDue() && running->IsRunning())
            running->RunWhenDue();
    }

    void AnimationStep::FinishNow(bool hasBegun) {
        if (!hasBegun)
            Begin(true);

        const Ref<ValueAnimation> running = m_Running;
        if (IsDone() || (hasBegun && WarnsThatItIsGone(*running)))
            return;

        running->Finish();
        if (running->IsRunning())
            running->CallOnDone();
    }

    void AnimationStep::LetGo() {
        if (!m_Running)
            return;

        m_Running->Stop();
        m_Running->LetGoOfFunctions();
    }

    MoveStep::MoveStep(const Ref<EntityMove>& pattern)
        : m_Pattern(pattern), m_EntityName(pattern->IsGone() ? LogStr::NoEntity : pattern->GetEntity().GetName()) {}

    void MoveStep::Reset() {
        LetGo();
        m_Running = nullptr;
    }

    void MoveStep::WarnThatItIsGone() {
        if (!std::exchange(m_HasWarned, true))
            LOG_WRN("[Motion] %s can't move %s, because it isn't there, so the sequence goes on without this step\n", GetName(), m_EntityName.c_str());
    }

    // Its entity went on the way. Once it is there, or another move has taken over, it can go
    bool MoveStep::IsLost() const {
        return m_Running->IsGone() && !m_Running->WasThereAtEnd();
    }

    // The scene moves it at each step, and here it is only waited for
    void MoveStep::Begin(bool isFrameOver) {
        if (m_Pattern->IsGone())
            WarnThatItIsGone();
        else if (m_Pattern->CanStart()) {
            m_Running = m_Pattern->Copy();
            m_Running->GetEntity().GetScene()->GetEntityMoves().Add(m_Running);
        }
    }

    void MoveStep::Advance(double seconds, bool isFrameOver) {
        if (!m_Running || !IsLost())
            return;

        WarnThatItIsGone();
        Reset();
    }

    void MoveStep::FinishNow(bool hasBegun) {
        if (hasBegun)
            Advance(0.0, true);
        else
            Begin(true);

        if (const Ref<EntityMove> running = m_Running)
            running->Finish();
    }

    void MoveStep::Stop() {
        if (m_Running)
            m_Running->Stop();
    }

    void MoveStep::LetGo() {
        Stop();
        if (m_Running)
            m_Running->LetGoOfFunctions();
    }

    // Without Seconds it lasts as long as the sequence, so what is skipped ends as if it had been watched
    void ChangeSpeedStep::Begin(bool isFrameOver) {
        m_Change.Stop();
        m_Change = m_Speeds.Add(m_Speed, m_Options, m_Owner);
    }

    // One with Seconds would be over by now
    void ChangeSpeedStep::BeginIfPassedOver() {
        if (!m_Options.Seconds && !m_Change.IsRunning())
            Begin(true);
    }

    bool TogetherStep::HasLostFunction() const {
        return std::any_of(m_Members.begin(), m_Members.end(), [](const Member& member) { return !member.IsDone() && member.Step->HasLostFunction(); });
    }

    // A member can stop the sequence, and then the others don't come any more. It can also add one, so nothing here holds on to the list
    void TogetherStep::RunMembers(const std::function<void(size_t member)>& run) {
        const bool wasRunning = std::exchange(m_IsRunningMembers, true);
        for (size_t i = 0; i < m_Members.size() && m_Sequence.IsRunning(); i++) {
            if (m_Added.NeverEnd(i, m_Members.size()))
                m_Sequence.Stop();
            else
                run(i);
        }

        for (Member& member : m_Members) {
            if (member.Ended == End::NotYet && member.IsDone())
                member.Ended = member.Step->EndsFrame() ? End::AtUnknownTime : End::InTime;
        }

        m_IsRunningMembers = wasRunning;
    }

    // By something else than its time, such as an event or a physics step
    void TogetherStep::NoteEndedMeanwhile() {
        for (Member& member : m_Members) {
            if (member.Ended == End::NotYet && member.HasBegun && member.Step->HasEnded())
                member.Ended = member.Step->EndsFrame() || member.Step->GetSecondsUntilDue() > 0.0 ? End::AtUnknownTime : End::InTime;
        }
    }

    void TogetherStep::Reset() {
        RemoveAdded();
        m_Added = AddedSteps();
        m_HasBegun = false;
        for (Member& member : m_Members) {
            member.HasBegun = member.IsFinishing = false;
            member.Ended = End::NotYet;
            member.Step->Reset();
        }
    }

    void TogetherStep::StartFrame() {
        m_Added.CountAnew();
        for (Member& member : m_Members) {
            if (member.HasBegun)
                member.Step->StartFrame();
            if (member.Ended == End::AtUnknownTime)
                member.Ended = End::InTime;
        }
    }

    // What a function adds while it runs is for that round. In the next one the function adds it again
    void TogetherStep::RemoveAdded() {
        const size_t kept = std::min(m_CountAtFirstBegin.value_or(m_Members.size()), m_Members.size());
        const std::vector<Member> added(m_Members.begin() + kept, m_Members.end());
        m_Members.resize(kept);

        for (const Member& member : added)
            member.Step->LetGo();
    }

    void TogetherStep::Begin(bool isFrameOver) {
        if (!m_CountAtFirstBegin)
            m_CountAtFirstBegin = m_Members.size();

        m_HasBegun = true;
        RunMembers([&](size_t i) {
            const Ref<SequenceStep> step = m_Members[i].Step;
            if (!std::exchange(m_Members[i].HasBegun, true))
                step->Begin(isFrameOver);
        });
    }

    // One that was added meanwhile begins now
    void TogetherStep::Advance(double seconds, bool isFrameOver) {
        if (seconds >= ListedTask::ShortestSeconds)
            m_Added.CountAnew();

        NoteEndedMeanwhile();
        RunMembers([&](size_t i) {
            const Ref<SequenceStep> step = m_Members[i].Step;
            if (!std::exchange(m_Members[i].HasBegun, true))
                step->Begin(isFrameOver);
            else if (!m_Members[i].IsDone())
                step->Advance(seconds, isFrameOver);
        });
    }

    void TogetherStep::FinishNow(bool hasBegun) {
        m_HasBegun = true;
        m_Added.CountAnew();
        for (Member& member : m_Members)
            member.IsFinishing = false;

        RunMembers([&](size_t i) { FinishMember(i); });
    }

    // A ship is put at its end before those who walk on it, and a parent before its child, whoever was added first
    void TogetherStep::FinishMember(size_t member) {
        if (std::exchange(m_Members[member].IsFinishing, true))
            return;

        const Ref<SequenceStep> step = m_Members[member].Step;
        for (const Entity& carrier : { step->GetCarrier(), step->GetMoved().GetParent() }) {
            for (size_t i = 0; i < m_Members.size() && m_Sequence.IsRunning(); i++) {
                const Entity moved = m_Members[i].Step->GetMoved();
                if (moved && carrier.IsPartOf(moved))
                    FinishMember(i);
            }
        }

        if (!m_Sequence.IsRunning())
            return;

        const bool hasBegun = std::exchange(m_Members[member].HasBegun, true);
        if (!hasBegun || !step->IsDone())
            step->FinishNow(hasBegun);
    }

    void TogetherStep::BeginIfPassedOver() {
        for (const Member& member : m_Members)
            member.Step->BeginIfPassedOver();
    }

    void TogetherStep::Stop() {
        for (const Member& member : m_Members)
            member.Step->Stop();
    }

    // The members go too, because a function of one can have captured the group itself
    void TogetherStep::LetGo() {
        for (const Member& member : std::exchange(m_Members, {}))
            member.Step->LetGo();
    }

    bool TogetherStep::IsDone() const {
        return std::all_of(m_Members.begin(), m_Members.end(), [](const Member& member) { return member.IsDone(); });
    }

    bool TogetherStep::OutlastsFinish() const {
        return std::any_of(m_Members.begin(), m_Members.end(), [](const Member& member) { return member.Step->OutlastsFinish(); });
    }

    // If one was ended by something else, such as an event, it isn't known when, so nothing of the frame is left for what follows
    bool TogetherStep::EndsFrame() const {
        return IsDone() && std::any_of(m_Members.begin(), m_Members.end(), [](const Member& member) { return member.Ended == End::AtUnknownTime; });
    }

    double TogetherStep::GetSecondsLeft() const {
        double longest = 0.0;
        for (const Member& member : m_Members)
            longest = std::max(longest, member.IsDone() ? 0.0 : member.Step->GetSecondsLeft());

        return longest;
    }

    // Its last step can have ended between two frames, and then the whole next one is for what follows.
    // A move arrives in the steps of this frame, so there the frame is over with it
    double TogetherStep::GetSecondsUntilDue() const {
        double next = Unknown, ofLastOnes = 0.0;
        for (const Member& member : m_Members) {
            if (!member.IsDone())
                next = std::min(next, member.HasBegun ? member.Step->GetSecondsUntilDue() : 0.0);
            else if (member.Ended == End::NotYet)
                ofLastOnes = std::max(ofLastOnes, member.Step->GetSecondsUntilDue());
        }

        return IsDone() ? ofLastOnes : next;
    }

    // After the last round it starts to count anew, because an earlier Repeat can come again with a later one
    void RepeatStep::Begin(bool isFrameOver) {
        if (m_Times == Forever)
            m_Round = 1;
        else
            m_Round = m_Round + 1 < m_Times ? m_Round + 1 : 0;
    }
}
