#pragma once

#include <functional>
#include <type_traits>
#include <utility>

#include <Core/Ref.h>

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

            m_Run = CreateRef<std::function<Result(Args...)>>(std::move(run));
            m_Owner = RunningScript::GetOwner();
        }

        explicit operator bool() const { return m_Run && (!m_Owner || *m_Owner); }

        Result operator()(Args... args) const {
            if (!*this)
                return Result();

            const Ref<std::function<Result(Args...)>> keptWhileItRuns = m_Run;
            RunningScript running(m_Owner ? *m_Owner : nullptr);

            return (*keptWhileItRuns)(std::forward<Args>(args)...);
        }

    private:
        Ref<std::function<Result(Args...)>> m_Run;
        Ref<NativeScript*> m_Owner;
    };
}
