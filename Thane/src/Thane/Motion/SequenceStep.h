#pragma once

#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <Events/Listener.h>
#include <Scene/OwnedFunction.h>

#include "EntityMove.h"
#include "SpeedChanges.h"
#include "ValueAnimation.h"

namespace Thane {
    class AddedSteps {
    public:
        bool NeverEnd(size_t step, size_t count);
        void CountAnew() { m_Looks = 0; }

    private:
        size_t m_CountAtLastLook = 0;
        int m_Looks = 0;
    };

    class SequenceStep {
    public:
        static constexpr double Unknown = std::numeric_limits<double>::infinity();

        virtual ~SequenceStep() = default;

        virtual const char* GetName() const = 0;
        virtual bool HasLostFunction() const { return false; }

        virtual Entity GetMoved() const { return {}; }
        virtual Entity GetCarrier() const { return {}; }

        virtual void Reset() {}
        virtual void StartFrame() {}
        virtual void Begin(bool isFrameOver) {}
        virtual void Advance(double seconds, bool isFrameOver) {}
        virtual void FinishNow(bool hasBegun) {}
        virtual void BeginIfPassedOver() {}
        virtual void Stop() {}
        virtual void LetGo() {}

        virtual bool IsDone() const = 0;
        virtual bool HasEnded() const { return IsDone(); }
        virtual bool EndsWithSequence() const { return false; }
        virtual bool GoesToFirst() const { return false; }
        virtual bool OutlastsFinish() const { return false; }
        virtual bool EndsFrame() const { return false; }

        virtual double GetSecondsLeft() const = 0;
        virtual double GetSecondsUntilDue() const { return GetSecondsLeft(); }
    };

    class DoStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Do";

        explicit DoStep(const OwnedFunction<void()>& function) : m_Function(function) {}

        const char* GetName() const override { return Name; }
        bool HasLostFunction() const override { return !m_Function; }

        void Reset() override { m_IsDone = false; }
        void Begin(bool isFrameOver) override;
        void FinishNow(bool hasBegun) override { Begin(true); }

        bool IsDone() const override { return m_IsDone; }
        double GetSecondsLeft() const override { return 0.0; }

    private:
        OwnedFunction<void()> m_Function;
        bool m_IsDone = false;
    };

    class WaitStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Wait";

        explicit WaitStep(float seconds) : m_Seconds(seconds), m_SecondsLeft(seconds) {}

        const char* GetName() const override { return Name; }

        void Reset() override { m_SecondsLeft = m_Seconds; }
        void Advance(double seconds, bool isFrameOver) override { m_SecondsLeft -= seconds; }

        bool IsDone() const override { return m_SecondsLeft <= 0.0; }
        double GetSecondsLeft() const override { return m_SecondsLeft; }

    private:
        float m_Seconds;
        double m_SecondsLeft;
    };

    class UntilStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Until";

        explicit UntilStep(const OwnedFunction<bool()>& isTrue) : m_IsTrue(isTrue) {}

        const char* GetName() const override { return Name; }
        bool HasLostFunction() const override { return !m_IsTrue; }

        void Reset() override { m_IsDone = false; }
        void Begin(bool isFrameOver) override;
        void Advance(double seconds, bool isFrameOver) override;

        bool IsDone() const override { return m_IsDone; }
        double GetSecondsLeft() const override { return Unknown; }

    private:
        OwnedFunction<bool()> m_IsTrue;
        bool m_WasAskedThisFrame = false;
        bool m_IsDone = false;
    };

    class UntilEventStep : public SequenceStep {
    public:
        static constexpr char Name[] = "UntilEvent";

        using ListenTo = std::function<Listener(const std::function<void()>&)>;

        explicit UntilEventStep(const ListenTo& listen) : m_Listen(listen) {}

        const char* GetName() const override { return Name; }

        void Reset() override;
        void StartFrame() override { m_WasHeardBeforeFrame = m_WasHeard; }
        void Begin(bool isFrameOver) override;
        void LetGo() override { m_Listener.Stop(); }

        bool IsDone() const override { return m_WasHeard; }
        double GetSecondsLeft() const override { return Unknown; }
        double GetSecondsUntilDue() const override { return m_WasHeardBeforeFrame ? 0.0 : Unknown; }

    private:
        ListenTo m_Listen;
        Listener m_Listener;
        bool m_WasHeard = false;
        bool m_WasHeardBeforeFrame = false;
    };

    class AnimationStep : public SequenceStep {
    public:
        AnimationStep(const char* name, const Ref<ValueAnimation>& pattern) : m_Name(name), m_Pattern(pattern), m_Target(pattern->GetTarget()) {}

        const char* GetName() const override { return m_Name; }
        bool HasLostFunction() const override { return m_Pattern->HasLostFunction(); }
        Entity GetMoved() const override { return m_Pattern->GetMoved(); }

        void Reset() override;
        void StartFrame() override { m_HadEndedBeforeFrame = HasEnded(); }
        void Begin(bool isFrameOver) override;
        void Advance(double seconds, bool isFrameOver) override;
        void FinishNow(bool hasBegun) override;
        void LetGo() override;

        bool IsDone() const override { return !m_Running || !m_Running->IsRunning(); }
        bool HasEnded() const override { return IsDone() || m_Running->IsGone(); }
        double GetSecondsLeft() const override;
        double GetSecondsUntilDue() const override;

    private:
        bool WarnsThatItIsGone(const ValueAnimation& animation);

        const char* m_Name;
        Ref<ValueAnimation> m_Pattern;
        std::string m_Target;
        Ref<ValueAnimation> m_Running;
        bool m_HadEndedBeforeFrame = false;
        bool m_HasWarned = false;
    };

    class MoveStep : public SequenceStep {
    public:
        explicit MoveStep(const Ref<EntityMove>& pattern);

        const char* GetName() const override { return m_Pattern->GetName(); }
        bool HasLostFunction() const override { return !(m_Running && (IsDone() || m_Running->IsGone())) && m_Pattern->HasLostFunction(); }
        Entity GetMoved() const override { return m_Pattern->IsGone() ? Entity() : m_Pattern->GetEntity(); }
        Entity GetCarrier() const override { return m_Pattern->IsGone() ? Entity() : m_Pattern->GetCarrier(); }

        void Reset() override;
        void Begin(bool isFrameOver) override;
        void Advance(double seconds, bool isFrameOver) override;
        void FinishNow(bool hasBegun) override;
        void Stop() override;
        void LetGo() override;

        bool IsDone() const override { return !m_Running || ((!m_Running->IsRunning() || m_Running->IsGone()) && !IsLost()); }
        bool HasEnded() const override { return IsDone() || m_Running->IsGone(); }
        double GetSecondsLeft() const override { return m_Running ? m_Running->GetSecondsLeft() : Unknown; }
        double GetSecondsUntilDue() const override { return Unknown; }

    private:
        bool IsLost() const;
        void WarnThatItIsGone();

        Ref<EntityMove> m_Pattern;
        std::string m_EntityName;
        Ref<EntityMove> m_Running;
        bool m_HasWarned = false;
    };

    class ChangeSpeedStep : public SequenceStep {
    public:
        static constexpr char Name[] = "ChangeSpeed";

        ChangeSpeedStep(float speed, const SpeedOptions& options, SpeedChanges& speeds, const Ref<ScriptOwner>& owner)
            : m_Speed(speed), m_Options(options), m_Speeds(speeds), m_Owner(owner) {}

        const char* GetName() const override { return Name; }

        void Begin(bool isFrameOver) override;
        void FinishNow(bool hasBegun) override { m_Change.Stop(); }
        void BeginIfPassedOver() override;
        void Stop() override { m_Change.Stop(); }
        void LetGo() override { Stop(); }

        bool IsDone() const override { return !m_Options.Seconds || !m_Change.IsRunning(); }
        bool EndsWithSequence() const override { return !m_Options.Seconds; }
        double GetSecondsLeft() const override { return m_Options.Seconds ? Unknown : 0.0; }
        double GetSecondsUntilDue() const override { return IsDone() ? 0.0 : Unknown; }

    private:
        float m_Speed;
        SpeedOptions m_Options;
        SpeedChanges& m_Speeds;
        Ref<ScriptOwner> m_Owner;

        TimeHandle m_Change;
    };

    class TogetherStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Together";

        explicit TogetherStep(TimedTask& sequence) : m_Sequence(sequence) {}

        void Add(const Ref<SequenceStep>& step) { m_Members.push_back({ step }); }
        bool IsOver() const { return m_HasBegun && !m_IsRunningMembers && IsDone(); }

        const char* GetName() const override { return Name; }
        bool HasLostFunction() const override;

        void Reset() override;
        void StartFrame() override;
        void Begin(bool isFrameOver) override;
        void Advance(double seconds, bool isFrameOver) override;
        void FinishNow(bool hasBegun) override;
        void BeginIfPassedOver() override;
        void Stop() override;
        void LetGo() override;

        bool IsDone() const override;
        bool OutlastsFinish() const override;
        bool EndsFrame() const override;
        double GetSecondsLeft() const override;
        double GetSecondsUntilDue() const override;

    private:
        enum class End { NotYet, InTime, AtUnknownTime };

        struct Member {
            Ref<SequenceStep> Step;
            bool HasBegun = false;
            bool IsFinishing = false;
            End Ended = End::NotYet;

            bool IsDone() const { return HasBegun && (Step->IsDone() || (IsFinishing && !Step->OutlastsFinish())); }
        };

        void RunMembers(const std::function<void(size_t member)>& run);
        void NoteEndedMeanwhile();
        void RemoveAdded();
        void FinishMember(size_t member);

        TimedTask& m_Sequence;
        std::vector<Member> m_Members;
        std::optional<size_t> m_CountAtFirstBegin;
        AddedSteps m_Added;

        bool m_HasBegun = false;
        bool m_IsRunningMembers = false;
    };

    class RepeatStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Repeat";

        explicit RepeatStep(int times) : m_Times(times) {}

        const char* GetName() const override { return Name; }
        void Begin(bool isFrameOver) override;

        bool IsDone() const override { return true; }
        bool GoesToFirst() const override { return m_Round > 0; }
        double GetSecondsLeft() const override { return m_Times - m_Round > 1 ? Unknown : 0.0; }

    private:
        int m_Times;
        int m_Round = 0;
    };
}
