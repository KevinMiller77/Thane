#pragma once

#include <functional>
#include <optional>

#include <Scene/OwnedFunction.h>

#include "Ease.h"
#include "ListedTask.h"

namespace Thane {
    struct RequiredSeconds {
        constexpr RequiredSeconds(float seconds) : Value(seconds) {}

        float Value;
    };

    struct AnimateOptions {
        RequiredSeconds Seconds;
        Thane::Ease Ease;
        std::function<void()> OnDone;
        bool UsesAppTime = false;
    };

    class ValueChange : public ListedTask {
    public:
        static std::optional<AnimateOptions> CheckOptions(AnimateOptions options, const char* name);

        ValueChange(const AnimateOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool IsDue() const override { return !m_HasRunThisFrame; }
        double GetPartOfFrame(float frameSeconds) const override;
        void RunWhenDue() override;
        void LetGoOfFunctions() override { m_OnDone = OwnedFunction<void()>(); }

    protected:
        virtual void Show(float part) = 0;

        void AddTime(float seconds) override;
        void RunToEnd() override;

    private:
        float m_Seconds;
        Ease m_Ease;
        OwnedFunction<void()> m_OnDone;

        double m_SecondsPassed = 0.0;
        bool m_HasRunThisFrame = false;
    };

    class AnimatedFunction : public ValueChange {
    public:
        AnimatedFunction(const OwnedFunction<void(float)>& function, const AnimateOptions& options, const Ref<ScriptOwner>& owner)
            : ValueChange(options, owner), m_Function(function) {}

        void EndIfFunctionIsGone() override;
        void LetGoOfFunctions() override;

    protected:
        void Show(float part) override;

    private:
        OwnedFunction<void(float)> m_Function;
    };
}
