#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <utility>

#include <Events/InputCodes.h>

namespace Thane {
    class MacMouse {
    public:
        bool Press(MouseCode button, int64_t eventNumber);
        bool Release(MouseCode button, int64_t eventNumber);

    private:
        std::map<MouseCode, int64_t> m_HeldBy;
        std::deque<std::pair<MouseCode, int64_t>> m_LastPresses;
    };
}
