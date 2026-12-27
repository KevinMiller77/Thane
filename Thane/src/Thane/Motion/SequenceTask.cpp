#include "SequenceTask.h"

#include <algorithm>
#include <utility>

#include <Debugging/DebugVariables.h>
#include <Utils/Logging.h>

namespace Thane {
    static int s_Count = 0;

    SequenceTask::SequenceTask(const SequenceOptions& options, const Ref<ScriptOwner>& owner, const std::optional<ScriptOwners>& functionOwners)
        : ListedTask(options.UsesAppTime, owner), m_FunctionOwners(functionOwners), m_Number(++s_Count) {}

    void SequenceTask::Add(const Ref<SequenceStep>& step) {
        m_Steps.push_back(step);
        m_StepCount = m_Steps.size();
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

        const double seconds = m_HasBegunStep ? std::min(m_Steps[m_Current]->GetSecondsLeft(), m_SecondsLeftOfFrame) : 0.0;
        return 1.0 - (m_SecondsLeftOfFrame - seconds) / frameSeconds;
    }

    void SequenceTask::AddTime(float seconds) {
        m_SecondsLeftOfFrame = seconds;
        m_HasRunThisFrame = false;
    }

    // One step or the part of it that is in this frame. The list asks again until the frame is over, so timers in between come in order
    void SequenceTask::RunWhenDue() {
        if (m_Current == m_Steps.size()) {
            Finish();
            return;
        }

        const Ref<SequenceStep> step = m_Steps[m_Current];
        if (!CanRun(*step))
            return;

        RunStep(*step);
        if (!IsRunning())
            return;

        if (step->IsDone())
            GoToNext();
        else
            m_HasRunThisFrame = m_SecondsLeftOfFrame <= 0.0 && step->GetSecondsLeft() > 0.0;
    }

    bool SequenceTask::CanRun(const SequenceStep& step) {
        if (!step.HasLostFunction())
            return true;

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

        const double seconds = std::min(step.GetSecondsLeft(), m_SecondsLeftOfFrame);
        m_SecondsLeftOfFrame -= seconds;
        step.Advance(seconds, m_SecondsLeftOfFrame <= 0.0);
    }

    void SequenceTask::GoToNext() {
        m_HasBegunStep = false;
        m_Current++;
        if (m_Current == m_Steps.size())
            Finish();
    }

    void SequenceTask::RunToEnd() {
        for (; m_Current < m_Steps.size() && IsRunning(); m_Current++) {
            const Ref<SequenceStep> step = m_Steps[m_Current];
            const bool hasBegun = std::exchange(m_HasBegunStep, false);
            const bool isDone = hasBegun && step->IsDone();
            if (!isDone && CanRun(*step))
                step->FinishNow(hasBegun);
        }

        LetGoOfFunctions();
    }

    // Out of the list first, because what a function has captured can add something when it goes
    void SequenceTask::LetGoOfFunctions() {
        for (const Ref<SequenceStep>& step : std::exchange(m_Steps, {}))
            step->LetGo();
    }
}
