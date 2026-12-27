#pragma once

#include <cmath>
#include <concepts>
#include <optional>
#include <type_traits>

#include <Math/Math.h>

#include "MotionCalls.h"
#include "ValueAnimation.h"

namespace Thane {
    template<typename T>
    concept WholeNumberVector = requires(const T& value) { requires std::is_integral_v<std::remove_cvref_t<decltype(value.X)>>; };

    template<typename T>
    concept ChangesInParts = !std::is_arithmetic_v<T> && !WholeNumberVector<T> && requires(const T& first, const T& second, float part) {
        { first + second } -> std::convertible_to<T>;
        { first - second } -> std::convertible_to<T>;
        { (first - second) * part } -> std::convertible_to<T>;
    };

    template<typename T>
    concept Animatable = std::is_same_v<T, int> || std::is_same_v<T, float> || ChangesInParts<T>;

    template<typename T>
    concept Turnable = std::is_same_v<T, float> || std::is_same_v<T, Vec2f> || std::is_same_v<T, Vec3f> || std::is_same_v<T, Vec4f>;

    template<Turnable T>
    T GetShortestTurn(T turn) {
        constexpr float fullTurn = 2.0f * MATH_PI;
        if constexpr (std::is_same_v<T, float>) {
            return std::remainder(turn, fullTurn);
        }
        else {
            for (int i = 0; i < (int)(sizeof(T) / sizeof(float)); i++)
                turn[i] = std::remainder(turn[i], fullTurn);

            return turn;
        }
    }

    template<Animatable T>
    class ValueWay {
    public:
        ValueWay(const T& to, const AnimateValueOptions<T>& options) : m_GivenFrom(options.From), m_TakesShortestTurn(options.ShortestTurn), m_From(to), m_To(to) {}

        bool HasGivenFrom() const { return m_GivenFrom.has_value(); }

        const T& BeginAt(const T& now) {
            m_From = m_GivenFrom.value_or(now);
            return m_From;
        }

        T GetValue(float part) const {
            if (part == 1.0f)
                return m_To;

            if constexpr (Turnable<T>) {
                if (m_TakesShortestTurn)
                    return m_From + GetShortestTurn(m_To - m_From) * part;
            }

            if constexpr (std::is_same_v<T, int>)
                return (int)std::lround(m_From + ((double)m_To - m_From) * part);
            else
                return m_From + (m_To - m_From) * part;
        }

    private:
        std::optional<T> m_GivenFrom;
        bool m_TakesShortestTurn;

        T m_From;
        T m_To;
    };

    template<typename T>
    std::optional<AnimateOptions> CheckAnimateValueOptions(const AnimateValueOptions<T>& options) {
        static_assert(Animatable<T>, "AnimateValue needs an int, a float, a Vec2f, Vec3f or Vec4f, or a type with +, - and * float. For anything else there is Animate");
        if (options.ShortestTurn && !Turnable<T>)
            ValueAnimation::ReportThatItCannotTurn();

        return ValueAnimation::CheckOptions(options.GetTiming(), MotionCalls::AnimateValue);
    }
}
