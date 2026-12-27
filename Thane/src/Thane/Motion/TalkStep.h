#pragma once

#include <Core/Ref.h>
#include <Dialogue/Talk.h>
#include <Dialogue/TalkOwner.h>
#include <Scene/OwnedFunction.h>

#include "SequenceStep.h"

namespace Thane {
    class Dialogue;

    class TalkStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Talk";

        TalkStep(const Ref<Dialogue>& dialogue, const TalkOwner& owner, const TalkOptions& options, const OwnedFunction<void()>& onDone)
            : m_Dialogue(dialogue), m_Owner(owner), m_Options(options), m_OnDone(onDone) {}

        const char* GetName() const override { return Name; }
        bool HasLostFunction() const override { return !HasTalked() && m_OnDone.HasLostOwner(); }

        void Reset() override { m_Talk = {}; }
        void Begin(bool isFrameOver) override;
        void FinishNow(bool hasBegun) override;
        void Stop() override { m_Talk.StopWithNextUpdate(); }
        void LetGo() override { m_OnDone = nullptr; }

        bool IsDone() const override { return !m_Talk.IsRunning(); }
        bool OutlastsFinish() const override { return m_Talk.IsRunning(); }

        double GetSecondsLeft() const override { return Unknown; }
        double GetSecondsUntilDue() const override { return IsDone() ? 0.0 : Unknown; }

    private:
        bool HasTalked() const { return m_Talk != Thane::Talk() && IsDone(); }

        Ref<Dialogue> m_Dialogue;
        TalkOwner m_Owner;
        TalkOptions m_Options;
        OwnedFunction<void()> m_OnDone;

        Talk m_Talk;
    };
}
