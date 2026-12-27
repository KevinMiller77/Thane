#pragma once

#include <concepts>
#include <type_traits>
#include <utility>

#include <Scene/OwnedFunction.h>

namespace Thane {
    template<typename Value, typename T>
    concept FixedValueOf = std::convertible_to<Value, T> && !std::is_invocable_v<Value&>
                           && (!std::same_as<T, bool> || std::same_as<std::remove_cvref_t<Value>, bool>);

    template<typename T>
    class Live {
    public:
        Live() = default;

        template<FixedValueOf<T> Value>
        Live(Value&& value) : m_Value(std::forward<Value>(value)) {}

        template<typename Function>
            requires std::is_invocable_r_v<T, Function&>
        Live(Function function) : m_Function(std::move(function)) {}

        template<FixedValueOf<T> Value = T>
        Live& operator=(Value&& value) {
            m_Value = std::forward<Value>(value);
            m_Function = nullptr;
            m_IsAsking = false;

            return *this;
        }

        template<typename Function>
            requires std::is_invocable_r_v<T, Function&>
        Live& operator=(Function function) {
            m_Function = std::move(function);
            m_IsAsking = false;

            return *this;
        }

        const T& Get() const { return m_Value; }

        void Update() {
            if (!m_Function)
                return;

            m_IsAsking = true;
            T answer = m_Function();

            const bool wasAssignedMeanwhile = !std::exchange(m_IsAsking, false);
            if (!wasAssignedMeanwhile)
                m_Value = std::move(answer);
        }

    private:
        T m_Value {};
        OwnedFunction<T()> m_Function;
        bool m_IsAsking = false;
    };
}
