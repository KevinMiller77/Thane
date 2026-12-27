#pragma once

#include <functional>
#include <limits>

#include <Events/Listener.h>
#include <Scene/OwnedFunction.h>

namespace Thane {
    class SequenceStep {
    public:
        static constexpr double Unknown = std::numeric_limits<double>::infinity();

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

    class WaitStep : public SequenceStep {
    public:
        static constexpr char Name[] = "Wait";

        explicit WaitStep(float seconds) : m_Seconds(seconds), m_SecondsLeft(seconds) {}

        const char* GetName() const override { return Name; }

        void Begin(bool isFrameOver) override { m_SecondsLeft = m_Seconds; }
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

        void Begin(bool isFrameOver) override;
        void LetGo() override { m_Listener.Stop(); }

        bool IsDone() const override { return m_WasHeard; }
        double GetSecondsLeft() const override { return Unknown; }

    private:
        ListenTo m_Listen;
        Listener m_Listener;
        bool m_WasHeard = false;
    };
}
