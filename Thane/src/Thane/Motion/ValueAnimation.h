#pragma once

#include <functional>
#include <optional>
#include <string>

#include <Scene/OwnedFunction.h>

#include "Ease.h"
#include "ListedTask.h"

namespace Thane {
    class Entity;

    struct RequiredSeconds {
        constexpr RequiredSeconds(float seconds) : Value(seconds) {}

        float Value;
    };

    struct AnimateOptions {
        RequiredSeconds Seconds;
        Thane::Ease Ease;
        float Delay = 0.0f;
        int Times = 1;
        bool GoesBack = false;
        std::function<void()> OnDone;
        bool UsesAppTime = false;
    };

    template<typename T>
    struct AnimateValueOptions {
        RequiredSeconds Seconds;
        Thane::Ease Ease;
        float Delay = 0.0f;
        int Times = 1;
        bool GoesBack = false;
        std::optional<T> From;
        std::function<void()> OnDone;
        bool ShortestTurn = false;
        bool UsesAppTime = false;

        AnimateOptions GetTiming() const { return { Seconds, Ease, Delay, Times, GoesBack, OnDone, UsesAppTime }; }
    };

    class ValueAnimation : public ListedTask {
    public:
        static std::optional<AnimateOptions> CheckOptions(AnimateOptions options, const char* name);
        static void ReportThatItCannotTurn();

        ValueAnimation(const AnimateOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool IsDue() const override { return !m_HasRunThisFrame && m_SecondsPassed >= 0.0; }
        double GetPartOfFrame(float frameSeconds) const override;

        virtual Ref<ValueAnimation> Copy() const = 0;
        virtual bool CanStart() const { return true; }
        virtual bool IsGone() const { return false; }
        virtual std::string GetTarget() const { return {}; }
        virtual Entity GetMoved() const;
        virtual bool HasLostFunction() const;

        void AddTime(float seconds) override;
        void RunWhenDue() override;
        void LetGoOfFunctions() override { m_OnDone = OwnedFunction<void()>(); }

    THANE_INTERNAL:
        double GetSecondsUntilDue() const { return m_HasBegun ? GetSecondsLeft() : -m_SecondsPassed; }
        void BeginWithoutDelay();
        void CallOnDone();

    protected:
        virtual bool Begin() { return true; }
        virtual bool CanShow() const { return true; }
        virtual void Show(float part) = 0;

        void RunToEnd() override;

    private:
        bool HasEnd() const { return m_Times != Forever; }
        double GetSecondsOfAll() const { return (double)m_Seconds * m_Times; }

        void BeginOnce();
        float GetPart() const;
        float GetPartOfTime(double time, float part) const;

        float m_Seconds;
        float m_Delay;
        Ease m_Ease;
        int m_Times;
        bool m_GoesBack;
        OwnedFunction<void()> m_OnDone;

        double m_SecondsPassed;
        bool m_HasBegun = false;
        bool m_HasRunThisFrame = false;
    };

    class AnimatedFunction : public ValueAnimation {
    public:
        AnimatedFunction(const OwnedFunction<void(float)>& function, const AnimateOptions& options, const Ref<ScriptOwner>& owner)
            : ValueAnimation(options, owner), m_Function(function) {}

        Ref<ValueAnimation> Copy() const override { return CreateRef<AnimatedFunction>(*this); }
        bool HasLostFunction() const override { return !m_Function || ValueAnimation::HasLostFunction(); }

        void EndIfFunctionIsGone() override;
        void LetGoOfFunctions() override;

    protected:
        void Show(float part) override;

    private:
        OwnedFunction<void(float)> m_Function;
    };
}
