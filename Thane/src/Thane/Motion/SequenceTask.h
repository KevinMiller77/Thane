#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include <Core/Ref.h>
#include <Dialogue/TalkOwner.h>
#include <Scene/ScriptOwners.h>

#include "ListedTask.h"
#include "Sequence.h"
#include "SequenceStep.h"
#include "SpeedChanges.h"

namespace Thane {
    struct SequenceOwner {
        Ref<ScriptOwner> Script;
        std::optional<ScriptOwners> OfFunctions;
        SpeedChanges* SceneSpeeds = nullptr;
        TalkOwner OfTalks;
    };

    class SequenceTask : public ListedTask {
    public:
        SequenceTask(const SequenceOptions& options, const SequenceOwner& owner);

        void Add(const Ref<SequenceStep>& step);
        void NoteThatItNeedsTime(const char* step, bool isInTogether);
        void NoteThatTimeStops(bool isInTogether);
        void NoteThatItRepeats();

        void Stop() override;
        void GoOnAtAnswers();

        int GetStep() const { return IsRunning() ? (int)m_Current + 1 : 0; }
        const SequenceOwner& GetSequenceOwner() const { return m_SequenceOwner; }

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        void StartFrame() override;
        bool IsDue() const override { return !m_HasRunThisFrame; }
        double GetPartOfFrame(float frameSeconds) const override;
        void RunWhenDue() override;
        void LetGoOfFunctions() override;

    protected:
        void AddTime(float seconds) override;
        void RunToEnd() override;
        bool OutlastsFinish() const override;

    private:
        bool CanRunCurrent();
        void RunStep(SequenceStep& step);
        void GoToNext();
        void GoToFirst();
        void WarnThatItNeverEnds();

        SequenceOwner m_SequenceOwner;
        std::vector<Ref<SequenceStep>> m_Steps;
        size_t m_StepCount = 0;
        AddedSteps m_Added;

        bool m_StopsTime = false;
        const char* m_LastThatNeedsTime = nullptr;
        std::optional<size_t> m_TogetherThatNeedsTime;

        size_t m_Current = 0;
        bool m_HasBegunStep = false;
        double m_SecondsOfRound = 0.0;

        double m_SecondsLeftOfFrame = 0.0;
        bool m_HasStartedFrame = false;
        bool m_HasRunThisFrame = false;

        int m_Number;
    };
}
