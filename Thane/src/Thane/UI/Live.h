#pragma once

#include <concepts>
#include <optional>
#include <type_traits>
#include <utility>

#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

#include "LiveFinder.h"

namespace Thane {
    template<typename Value, typename T>
    concept FixedValueOf = std::convertible_to<Value, T> && !std::is_invocable_v<Value&>
                           && (!std::same_as<T, bool> || std::same_as<std::remove_cvref_t<Value>, bool>);

    template<typename T>
    struct WithoutOptional : std::type_identity<T> {};
    template<typename T>
    struct WithoutOptional<std::optional<T>> : std::type_identity<T> {};

    template<typename T>
    using GivenValue = typename WithoutOptional<T>::type;

    template<typename T>
    class Live {
    public:
        Live() { LiveFinder::AddMade(this); }
        Live(const Live& other) : m_Value(other.m_Value), m_Function(other.m_Function) { LiveFinder::AddMade(this); }
        Live& operator=(const Live& other) {
            m_Value = other.m_Value;
            m_Function = other.m_Function;
            m_IsAsking = false;

            return *this;
        }

        template<FixedValueOf<T> Value>
        Live(Value&& value) : m_Value(std::forward<Value>(value)) { LiveFinder::AddMade(this); }

        template<typename Function>
            requires std::is_invocable_r_v<T, Function&>
        Live(Function function) : m_Function(std::move(function)) { LiveFinder::AddMade(this); }

        template<FixedValueOf<T> Value = GivenValue<T>>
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
        void Change(const T& value) { m_Value = value; }

        void Update() {
            if (m_IsAsking || !m_Function.CanCallOrWarn())
                return;

            m_IsAsking = true;
            T answer = m_Function.CallAsOwners();

            const bool wasAssignedMeanwhile = !std::exchange(m_IsAsking, false);
            if (!wasAssignedMeanwhile)
                m_Value = std::move(answer);
        }

    THANE_INTERNAL:
        bool HasFunction() const { return m_Function.m_Given != nullptr; }
        bool CanChange() const { return !HasFunction() || m_Function; }

    private:
        T m_Value {};
        OwnedFunction<T()> m_Function;
        bool m_IsAsking = false;
    };

    template<typename T>
    constexpr bool IsLive = false;
    template<typename T>
    constexpr bool IsLive<Live<T>> = true;
}
