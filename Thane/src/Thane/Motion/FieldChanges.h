#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <Core/ThaneInternal.h>

namespace Thane {
    class ComponentChange;

    class FieldChanges {
    THANE_INTERNAL:
        void TakeOver(ComponentChange& next);
        void Remove(ComponentChange& change);

    private:
        std::unordered_map<uint32_t, std::vector<ComponentChange*>> m_ByEntity;
    };
}
