#include "MacMouse.h"

#include <algorithm>
#include <limits>
#include <set>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr int64_t s_NoNumber = 0;
    static constexpr size_t s_PressesKept = 8;

    // False for one the game has heard already. Clicks that bring the window to the front can come a second time, but presses made by programs have no number
    bool MacMouse::Press(MouseCode button, int64_t eventNumber) {
        const std::pair<MouseCode, int64_t> press = { button, eventNumber };
        const bool cameBefore = std::find(m_LastPresses.begin(), m_LastPresses.end(), press) != m_LastPresses.end();
        if (cameBefore && eventNumber != s_NoNumber) {
            LOG_INF("[MacOS] Press %lld of the mouse came again and doesn't count\n", (long long)eventNumber);
            return false;
        }

        m_HeldBy[button] = eventNumber;

        m_LastPresses.push_back(press);
        if (m_LastPresses.size() > s_PressesKept)
            m_LastPresses.pop_front();

        return true;
    }

    // False if it ends another press than the one that holds the button. A press and its release have the same number
    bool MacMouse::Release(MouseCode button, int64_t eventNumber) {
        const auto held = m_HeldBy.find(button);
        if (held == m_HeldBy.end() || held->second != eventNumber)
            return false;

        m_HeldBy.erase(held);

        return true;
    }

    // While the window is dragged or resized, macOS keeps the release for itself. Each bit of buttonsDown is a button that is really down
    std::vector<MouseCode> MacMouse::ReleaseLost(uint64_t buttonsDown) {
        if (m_HeldBy.empty())
            return {};

        std::set<MouseCode> down;
        for (int number = 0; number < std::numeric_limits<uint64_t>::digits; number++) {
            if (buttonsDown >> number & 1)
                down.insert(FindButton(number));
        }

        std::vector<MouseCode> lost;
        for (const auto& [button, eventNumber] : m_HeldBy) {
            if (!down.contains(button))
                lost.push_back(button);
        }

        for (MouseCode button : lost)
            m_HeldBy.erase(button);

        return lost;
    }

    MouseCode MacMouse::FindButton(int64_t number) {
        switch (number) {
            case 0:  return MouseCode::ButtonLeft;
            case 1:  return MouseCode::ButtonRight;
            case 2:  return MouseCode::ButtonMiddle;
            case 3:  return MouseCode::ButtonLast;
            default: return MouseCode::ButtonNext;
        }
    }
}
