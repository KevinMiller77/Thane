#include "SequenceTask.h"

#include <algorithm>
#include <utility>

#include <Debugging/DebugVariables.h>
#include <Utils/Logging.h>

namespace Thane {
    static int s_Count = 0;

    SequenceTask::SequenceTask(const SequenceOptions& options, const SequenceOwner& owner)
        : ListedTask(options.UsesAppTime, owner.Script), m_SequenceOwner(owner), m_Number(++s_Count) {}

    void SequenceTask::Add(const Ref<SequenceStep>& step) {
        m_Steps.push_back(step);
        m_StepCount = m_Steps.size();
    }

    // At speed 0 the time of the sequence stands still with the scene. A Together is added once it has all its steps, so until then the count is its place
    void SequenceTask::NoteThatItNeedsTime(const char* step, bool isInTogether) {
        m_LastThatNeedsTime = step;
        if (isInTogether)
            m_TogetherThatNeedsTime = m_Steps.size();

        if (m_StopsTime)
            WarnThatItNeverEnds();
    }

    // Those in the same Together run at the same time, so there it doesn't matter which one is first
    void SequenceTask::NoteThatTimeStops(bool isInTogether) {
        m_StopsTime = !IgnoresSceneSpeed();
        if (m_StopsTime && isInTogether && m_TogetherThatNeedsTime == m_Steps.size())
            WarnThatItNeverEnds();
    }

    // The speed goes on into the next round, and there it comes before all steps
    void SequenceTask::NoteThatItRepeats() {
        if (m_StopsTime && m_LastThatNeedsTime)
            WarnThatItNeverEnds();
    }

    // Once for each speed
    void SequenceTask::WarnThatItNeverEnds() {
        m_StopsTime = false;
        LOG_WRN("[Motion] %s in a sequence never ends, because its ChangeSpeed(0) stops the time of the scene. Give the ChangeSpeed Seconds, or the sequence UsesAppTime\n", m_LastThatNeedsTime);
    }

    // Now and not in the next update, or a speed and a move would go on for one more frame
    void SequenceTask::Stop() {
        ListedTask::Stop();
        for (size_t i = 0; i < m_Steps.size() && i <= m_Current; i++)
            m_Steps[i]->Stop();
    }

    // The player is back in it, so what comes now is played, and all is as if it had been watched until here
    void SequenceTask::GoOnAtAnswers() {
        if (!IsFinishing() || !IsRunning())
            return;

        GoOnUnfinished();
        for (size_t i = 0; i < m_Steps.size() && i <= m_Current; i++)
            m_Steps[i]->BeginIfPassedOver();
    }

    // In steps, because how long an Until takes isn't known
    float SequenceTask::GetProgress() const {
        return m_StepCount > 0 ? (float)m_Current / (float)m_StepCount : 0.0f;
    }

    float SequenceTask::GetSecondsLeft() const {
        double seconds = 0.0;
        for (size_t i = m_Current; i < m_Steps.size(); i++)
            seconds += m_Steps[i]->GetSecondsLeft();

        return (float)seconds;
    }

    // When the current step is over, or the end of the frame if that comes first
    double SequenceTask::GetPartOfFrame(float frameSeconds) const {
        if (frameSeconds <= 0.0f)
            return 0.0;

        const double seconds = m_HasBegunStep ? std::min(m_Steps[m_Current]->GetSecondsUntilDue(), m_SecondsLeftOfFrame) : 0.0;
        return 1.0 - (m_SecondsLeftOfFrame - seconds) / frameSeconds;
    }

    // Before the physics steps, so the current step can tell what they end from what had ended before
    void SequenceTask::StartFrame() {
        m_HasStartedFrame = true;
        if (m_HasBegunStep)
            m_Steps[m_Current]->StartFrame();
    }

    // A list that is updated without the app has no physics steps, and there the frame starts with its time
    void SequenceTask::AddTime(float seconds) {
        if (!m_HasStartedFrame)
            StartFrame();

        m_HasStartedFrame = false;
        m_SecondsLeftOfFrame = seconds;
        m_HasRunThisFrame = false;
        m_Added.CountAnew();
    }

    // One step or the part of it that is in this frame. The list asks again until the frame is over, so timers in between come in order
    void SequenceTask::RunWhenDue() {
        if (m_Current == m_Steps.size()) {
            Finish();
            return;
        }

        const Ref<SequenceStep> step = m_Steps[m_Current];
        if (!CanRunCurrent())
            return;

        RunStep(*step);
        const bool hasFinishedItself = !IsRunning() || m_Steps[m_Current] != step;
        if (hasFinishedItself)
            return;

        if (!step->IsDone()) {
            m_HasRunThisFrame = m_SecondsLeftOfFrame <= 0.0 && step->GetSecondsUntilDue() > 0.0;
        }
        else if (IsFinishing()) {
            FinishRest();
        }
        else if (step->GoesToFirst()) {
            GoToFirst();
        }
        else {
            GoToNext();
        }
    }

    // If it can't, the sequence is stopped
    bool SequenceTask::CanRunCurrent() {
        const SequenceStep& step = *m_Steps[m_Current];
        const bool neverEnds = m_Added.NeverEnd(m_Current, m_Steps.size());
        if (!neverEnds && !step.HasLostFunction())
            return true;

        if (!neverEnds)
            LOG_WRN("[Motion] A sequence ends at step %zu of %zu, %s, because the script that gave its function is gone\n", m_Current + 1, m_StepCount, step.GetName());
        Stop();

        return false;
    }

    void SequenceTask::RunStep(SequenceStep& step) {
        if (!std::exchange(m_HasBegunStep, true)) {
            if (DebugVariables::IsSwitchedOn(DebugVariables::Sequences))
                LOG_INF("[Motion] Sequence %d is at step %zu of %zu, %s\n", m_Number, m_Current + 1, m_StepCount, step.GetName());

            step.Begin(m_SecondsLeftOfFrame <= 0.0);
            return;
        }

        const double seconds = std::min(step.GetSecondsUntilDue(), m_SecondsLeftOfFrame);
        m_SecondsLeftOfFrame -= seconds;
        m_SecondsOfRound += seconds;
        if (seconds >= ShortestSeconds)
            m_Added.CountAnew();

        step.Advance(seconds, m_SecondsLeftOfFrame <= 0.0);
        if (step.EndsFrame())
            m_SecondsOfRound += std::exchange(m_SecondsLeftOfFrame, 0.0);
    }

    void SequenceTask::GoToNext() {
        m_HasBegunStep = false;
        m_Current++;
        if (m_Current < m_Steps.size())
            return;

        if (m_Steps.back()->EndsWithSequence())
            LOG_WRN("[Motion] The last step of a sequence is %s without Seconds, which does nothing, because it lasts as long as the sequence\n", m_Steps.back()->GetName());

        Finish();
    }

    // A round that takes almost no time would never let the frame end, so the next one waits for the next frame
    void SequenceTask::GoToFirst() {
        for (size_t i = 0; i <= m_Current; i++)
            m_Steps[i]->Reset();

        m_HasBegunStep = false;
        m_Current = 0;
        m_HasRunThisFrame = std::exchange(m_SecondsOfRound, 0.0) < ShortestSeconds;
    }

    // Until a talk that has come to its answers or is still being skipped
    void SequenceTask::RunToEnd() {
        m_Added.CountAnew();
        for (; m_Current < m_Steps.size() && IsRunning(); m_Current++) {
            const Ref<SequenceStep> step = m_Steps[m_Current];
            const bool hasBegun = std::exchange(m_HasBegunStep, false);
            const bool isDone = hasBegun && step->IsDone();
            if (!isDone && CanRunCurrent())
                step->FinishNow(hasBegun);

            if (IsRunning() && step->OutlastsFinish()) {
                m_HasBegunStep = true;
                return;
            }
        }

        LetGoOfFunctions();
    }

    bool SequenceTask::OutlastsFinish() const {
        return IsRunning() && m_Current < m_Steps.size();
    }

    // Out of the list first, because what a function has captured can add something when it goes
    void SequenceTask::LetGoOfFunctions() {
        for (const Ref<SequenceStep>& step : std::exchange(m_Steps, {}))
            step->LetGo();
    }
}
