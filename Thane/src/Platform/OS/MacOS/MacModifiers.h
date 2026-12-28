#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include <Events/InputCodes.h>

namespace Thane {
    class MacModifiers {
    public:
        using Change = std::pair<KeyCode, bool>;

        void BeginWith(uint64_t held);
        std::vector<Change> ChangeTo(uint64_t held);

    private:
        uint64_t m_Held = 0;
    };
}
