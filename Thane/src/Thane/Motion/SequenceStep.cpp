#include "SequenceStep.h"

#include <utility>

#include <Utils/Logging.h>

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

    bool ChangeStep::WarnsThatItIsGone(const ValueChange& change) const {
        if (!change.IsGone())
            return false;

        LOG_WRN("[Motion] %s can't change %s, because it isn't there, so the sequence goes on without this step\n", m_Name, m_Target.c_str());
        return true;
    }

    // Another change can have taken the field over, and then the rest of the frame is for the next step
    double ChangeStep::GetSecondsLeft() const {
        if (!m_Running)
            return m_Pattern->GetSecondsLeft();

        return m_Running->IsRunning() ? m_Running->GetSecondsLeft() : 0.0;
    }

    double ChangeStep::GetSecondsUntilDue() const {
        return IsDone() || m_Running->IsGone() ? 0.0 : m_Running->GetSecondsUntilDue();
    }

    // A copy each time, because with Repeat its turn comes again
    void ChangeStep::Begin(bool isFrameOver) {
        LetGo();
        m_Running = nullptr;

        if (WarnsThatItIsGone(*m_Pattern) || !m_Pattern->CanStart())
            return;

        m_Running = m_Pattern->Copy();
        m_Running->BeginWithoutDelay();
    }

    // Its function can stop the sequence, which lets go of the change while it runs
    void ChangeStep::Advance(double seconds, bool isFrameOver) {
        const Ref<ValueChange> running = m_Running;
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

    void ChangeStep::FinishNow(bool hasBegun) {
        if (!hasBegun)
            Begin(true);

        const Ref<ValueChange> running = m_Running;
        if (IsDone() || (hasBegun && WarnsThatItIsGone(*running)))
            return;

        running->Finish();
        if (running->IsRunning())
            running->CallOnDone();
    }

    void ChangeStep::LetGo() {
        if (!m_Running)
            return;

        m_Running->Stop();
        m_Running->LetGoOfFunctions();
    }

    // Without Seconds it lasts as long as the sequence, so what is skipped ends as if it had been watched
    void ChangeSpeedStep::Begin(bool isFrameOver) {
        m_Change.Stop();
        m_Change = m_Speeds.Add(m_Speed, m_Options, m_Owner);
    }
}
