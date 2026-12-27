#include "Ease.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <Math/Math.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_BackOvershoot = 1.70158f;
    static constexpr float s_BackOvershootBothWays = 1.525f;
    static constexpr float s_ElasticPeriod = 0.3f;
    static constexpr float s_ElasticPeriodBothWays = 0.45f;

    static float GetOutBounce(float part) {
        constexpr float height = 7.5625f, width = 2.75f;
        for (const auto& [end, middle, bottom] : { std::array { 1.0f, 0.0f, 0.0f }, std::array { 2.0f, 1.5f, 0.75f }, std::array { 2.5f, 2.25f, 0.9375f } }) {
            if (part < end / width)
                return height * (part - middle / width) * (part - middle / width) + bottom;
        }

        const float last = part - 2.625f / width;
        return height * last * last + 0.984375f;
    }

    static float GetInElastic(float part, float period) {
        return -std::pow(2.0f, 10.0f * part - 10.0f) * std::sin((part - 1.0f - period / 4.0f) * 2.0f * MATH_PI / period);
    }

    static float GetInBack(float part, float overshoot) {
        return part * part * ((overshoot + 1.0f) * part - overshoot);
    }

    Ease Ease::Steps(int count) {
        if (count < 1)
            LOG_ERR("[Motion] Ease::Steps(%d) has no step, so it is taken as 1\n", count);

        return { Shape::Steps, Way::None, std::max(count, 1) };
    }

    // Exact at both ends, whatever the formula rounds to
    float Ease::Apply(float part) const {
        if (part <= 0.0f || part >= 1.0f)
            return part <= 0.0f ? 0.0f : 1.0f;

        if (m_Shape == Shape::Steps)
            return std::floor(part * (float)m_Number) / (float)m_Number;

        const bool isSecondHalf = m_Way == Way::InOut && part >= 0.5f;
        if (m_Way == Way::Out || isSecondHalf)
            return 1.0f - (isSecondHalf ? ApplyIn(2.0f - 2.0f * part) * 0.5f : ApplyIn(1.0f - part));

        return m_Way == Way::InOut ? ApplyIn(2.0f * part) * 0.5f : ApplyIn(part);
    }

    // The slow start. The other ways are made from it by turning it around
    float Ease::ApplyIn(float part) const {
        const bool isBothWays = m_Way == Way::InOut;
        switch (m_Shape) {
            case Shape::Sine:    return 1.0f - std::cos(part * MATH_PI * 0.5f);
            case Shape::Quad:    return part * part;
            case Shape::Cubic:   return part * part * part;
            case Shape::Quart:   return part * part * part * part;
            case Shape::Expo:    return std::pow(2.0f, 10.0f * part - 10.0f);
            case Shape::Back:    return GetInBack(part, isBothWays ? s_BackOvershoot * s_BackOvershootBothWays : s_BackOvershoot);
            case Shape::Elastic: return GetInElastic(part, isBothWays ? s_ElasticPeriodBothWays : s_ElasticPeriod);
            case Shape::Bounce:  return 1.0f - GetOutBounce(1.0f - part);
            default:             return part;
        }
    }
}
