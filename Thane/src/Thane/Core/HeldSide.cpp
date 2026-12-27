#include "HeldSide.h"

#include <cmath>
#include <utility>

#include "InputSettings.h"

namespace Thane {
    static float FindDirection(float amount, float before) {
        const bool wasOnSide = amount * before > 0.0f;
        return InputSettings::GetCurrent().AxisSide.IsPressed(std::abs(amount), wasOnSide) ? std::copysign(1.0f, amount) : 0.0f;
    }

    // The stronger side counts, but near 45 degrees a stick stays on its side until the other one is clearly stronger. Of two keys that are equally strong, the one that is new
    static bool IsMoreSideways(const Vec2f& value, const Vec2f& direction, const Vec2f& before, std::optional<Side> side) {
        if (direction.X == 0.0f || direction.Y == 0.0f)
            return direction.X != 0.0f;

        const float lead = std::abs(value.X) - std::abs(value.Y);
        const bool isNewX = direction.X != before.X, isNewY = direction.Y != before.Y;
        if (!side || (lead == 0.0f && isNewX != isNewY))
            return lead != 0.0f ? lead > 0.0f : isNewX && !isNewY;

        const PressPoint& axis = InputSettings::GetCurrent().AxisSide;
        const float clearlyStronger = axis.PressedFrom - axis.LetGoBelow;
        const bool isSideways = side == Side::Left || side == Side::Right;

        return isSideways ? lead >= -clearlyStronger : lead > clearlyStronger;
    }

    static bool IsHeld(std::optional<Side> side, const Vec2f& direction) {
        return (side == Side::Right && direction.X > 0.0f) || (side == Side::Left && direction.X < 0.0f) ||
               (side == Side::Top && direction.Y > 0.0f) || (side == Side::Bottom && direction.Y < 0.0f);
    }

    // True when the focus has to go one further. Letting go of the second key leads back to the first one, which has counted already
    bool HeldSide::StepsTo(const Vec2f& value) {
        const Vec2f direction = { FindDirection(value.X, m_Direction.X), FindDirection(value.Y, m_Direction.Y) };
        const Vec2f before = std::exchange(m_Direction, direction);
        if (!IsHeld(m_Before, direction))
            m_Before.reset();
        if (direction == Vec2f()) {
            m_Side.reset();
            return false;
        }

        const bool isSideways = IsMoreSideways(value, direction, before, m_Side);
        const Side side = isSideways ? (direction.X > 0.0f ? Side::Right : Side::Left) : (direction.Y > 0.0f ? Side::Top : Side::Bottom);
        if (side == m_Side)
            return false;

        const bool isLetGo = !IsHeld(m_Side, direction);
        const bool leadsBack = isLetGo && side == m_Before;
        m_Before = isLetGo ? std::nullopt : m_Side;
        m_Side = side;

        return !leadsBack;
    }
}
