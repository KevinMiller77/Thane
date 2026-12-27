#pragma once

#include <optional>
#include <type_traits>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "ListedTask.h"
#include "Sequence.h"
#include "TimeHandle.h"
#include "ValueChange.h"

namespace Thane {
    class ComponentChange;
    class Entity;
    class EntityMove;
    struct SequenceOwner;

    struct AfterOptions {
        bool UsesAppTime = false;
    };

    struct EveryOptions {
        int Times = Forever;
        bool StartsAtOnce = false;
        bool UsesAppTime = false;
    };

    class TimedCall : public ListedTask {
    THANE_INTERNAL:
        TimedCall(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner);

        float GetProgress() const override;
        float GetSecondsLeft() const override;

        bool IsTimer() const override { return true; }

        void AddTime(float seconds) override { m_SecondsLeft -= seconds; }
        bool IsDue() const override { return m_SecondsLeft <= 0.0; }
        double GetPartOfFrame(float frameSeconds) const override;
        void RunWhenDue() override;

        void EndIfFunctionIsGone() override;
        void LetGoOfFunctions() override { m_Function = OwnedFunction<void()>(); }

    protected:
        void RunToEnd() override;

    private:
        void CallOnce();

        float m_Seconds;
        OwnedFunction<void()> m_Function;

        double m_SecondsLeft;
        int m_TimesLeft;
    };

    class TimedCalls {
    public:
        TimedCalls() = default;
        ~TimedCalls();

        TimedCalls(const TimedCalls&) = delete;
        TimedCalls& operator=(const TimedCalls&) = delete;

        template<typename Component, typename T>
        TimeHandle Change(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const ChangeOptions<std::type_identity_t<T>>& options, const Ref<ScriptOwner>& owner = nullptr);

    THANE_INTERNAL:
        TimeHandle After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options = {}, const Ref<ScriptOwner>& owner = nullptr);
        TimeHandle Every(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options = {}, const Ref<ScriptOwner>& owner = nullptr);
        TimeHandle Animate(const OwnedFunction<void(float)>& function, const AnimateOptions& options, const Ref<ScriptOwner>& owner = nullptr);
        TimeHandle Move(const Ref<EntityMove>& move);
        Sequence StartSequence(const SequenceOptions& options = {});
        Sequence StartSequence(const SequenceOptions& options, const SequenceOwner& owner);
        void StopAll();

        size_t CountRunningTimers(const Ref<ScriptOwner>& owner) const;

        void Update(float seconds, float appSeconds) { Run(seconds, appSeconds); }
        void UpdateInPause(float appSeconds) { Run(std::nullopt, appSeconds); }

    private:
        TimeHandle Start(const Ref<ComponentChange>& change);
        TimeHandle Add(const Ref<ListedTask>& task);

        void Run(std::optional<float> seconds, float appSeconds);
        void RemoveEnded();

        std::vector<Ref<ListedTask>> m_Tasks;
    };
}
