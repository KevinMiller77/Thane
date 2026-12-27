#pragma once

#include <Scene/OwnedFunction.h>

namespace Thane {
    class SequenceStep {
    public:
        virtual ~SequenceStep() = default;

        virtual const char* GetName() const = 0;
        virtual bool HasLostFunction() const { return false; }

        virtual void Begin(bool isFrameOver) {}
        virtual void Advance(double seconds, bool isFrameOver) {}
        virtual void FinishNow(bool hasBegun) {}
        virtual void LetGo() {}

        virtual bool IsDone() const = 0;
        virtual double GetSecondsLeft() const = 0;
    };

    class DoStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Do";

        explicit DoStep(const OwnedFunction<void()>& function) : m_Function(function) {}

        const char* GetName() const override { return Name; }
        bool HasLostFunction() const override { return !m_Function; }

        void Begin(bool isFrameOver) override;
        void FinishNow(bool hasBegun) override { Begin(true); }

        bool IsDone() const override { return m_IsDone; }
        double GetSecondsLeft() const override { return 0.0; }

    private:
        OwnedFunction<void()> m_Function;
        bool m_IsDone = false;
    };
}
