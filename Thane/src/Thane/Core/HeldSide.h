#pragma once

#include <optional>

#include <Math/Math.h>
#include <UI/Side.h>

namespace Thane {
    class HeldSide {
    public:
        bool StepsTo(const Vec2f& value);
        std::optional<Side> Get() const { return m_Side; }

    private:
        Vec2f m_Direction;
        std::optional<Side> m_Side;
        std::optional<Side> m_Before;
    };
}
