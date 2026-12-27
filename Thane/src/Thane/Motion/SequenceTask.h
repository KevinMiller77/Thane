#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <Core/Ref.h>
#include <Scene/ScriptOwners.h>

#include "ListedTask.h"
#include "Sequence.h"
#include "SequenceStep.h"

namespace Thane {
    class SequenceTask : public ListedTask {
    public:
        SequenceTask(const SequenceOptions& options, const Ref<ScriptOwner>& owner, const std::optional<ScriptOwners>& functionOwners);

        void Add(const Ref<SequenceStep>& step);

        int GetStep() const { return IsRunning() ? (int)m_Current + 1 : 0; }
        const std::optional<ScriptOwners>& GetFunctionOwners() const { return m_FunctionOwners; }

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool IsDue() const override { return !m_HasRunThisFrame; }
        double GetPartOfFrame(float frameSeconds) const override;
        void RunWhenDue() override;
        void LetGoOfFunctions() override;

    protected:
        void AddTime(float seconds) override;
        void RunToEnd() override;

    private:
        bool CanRun(const SequenceStep& step);
        void RunStep(SequenceStep& step);
        void GoToNext();

        std::optional<ScriptOwners> m_FunctionOwners;
        std::vector<Ref<SequenceStep>> m_Steps;
        size_t m_StepCount = 0;

        size_t m_Current = 0;
        bool m_HasBegunStep = false;

        double m_SecondsLeftOfFrame = 0.0;
        bool m_HasRunThisFrame = false;

        int m_Number;
    };
}
