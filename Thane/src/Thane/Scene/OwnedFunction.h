#pragma once

#include <functional>
#include <type_traits>
#include <utility>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

#include "RunningScript.h"

namespace Thane {
    template<typename Signature>
    class OwnedFunction;

    template<typename T>
    constexpr bool IsOwnedFunction = false;
    template<typename Signature>
    constexpr bool IsOwnedFunction<OwnedFunction<Signature>> = true;

    template<typename Result, typename... Args>
    class OwnedFunction<Result(Args...)> {
    public:
        OwnedFunction() = default;
        OwnedFunction(std::nullptr_t) {}

        template<typename Function>
            requires (!IsOwnedFunction<Function> && std::is_invocable_r_v<Result, Function&, Args...>)
        OwnedFunction(Function function) {
            std::function<Result(Args...)> run(std::move(function));
            if (!run || RunningScript::RefuseUnreadyScript())
                return;

            m_Given = CreateRef<GivenFunction>(GivenFunction { std::move(run), RunningScript::GetOwners() });
        }

        template<typename Function>
            requires (!IsOwnedFunction<Function> && std::is_invocable_r_v<Result, Function&, Args...>)
        OwnedFunction& operator=(Function function) {
            return *this = OwnedFunction(std::move(function));
        }

        explicit operator bool() const { return m_Given && m_Given->Owners.AreAllThere(); }

        Result operator()(Args... args) const {
            if (!CanCallOrWarn())
                return Result();

            return CallAsOwners(std::forward<Args>(args)...);
        }

    THANE_INTERNAL:
        bool HasLostOwner() const { return m_Given && !m_Given->Owners.AreAllThere(); }

    private:
        struct GivenFunction {
            std::function<Result(Args...)> Run;
            ScriptOwners Owners;
        };

        bool CanCallOrWarn() const {
            const bool canCall = (bool)*this;
            if (m_Given && !canCall)
                m_Given->Owners.WarnThatOneIsGone();

            return canCall;
        }

        Result CallAsOwners(Args... args) const {
            const Ref<GivenFunction> keptWhileItRuns = m_Given;
            RunningScript running(keptWhileItRuns->Owners);

            return keptWhileItRuns->Run(std::forward<Args>(args)...);
        }

        Ref<GivenFunction> m_Given;

        template<typename T>
        friend class Live;
    };
}
