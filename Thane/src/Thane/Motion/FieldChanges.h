#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <Core/ThaneInternal.h>

namespace Thane {
    class ComponentChange;
    class Entity;

    class FieldChanges {
    THANE_INTERNAL:
        void TakeOver(ComponentChange& next);
        void StopMoving(const Entity& entity);
        void Remove(ComponentChange& change);

        bool IsMoving(const Entity& entity) const;

    private:
        std::unordered_map<uint32_t, std::vector<ComponentChange*>> m_ByEntity;
    };
}
