#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <Core/ThaneInternal.h>

namespace Thane {
    class ComponentAnimation;
    class Entity;

    class FieldAnimations {
    THANE_INTERNAL:
        void TakeOver(ComponentAnimation& next);
        void StopMoving(const Entity& entity);
        void Remove(ComponentAnimation& animation);

        bool IsMoving(const Entity& entity) const;
        bool IsTranslating(const Entity& entity) const;

    private:
        std::unordered_map<uint32_t, std::vector<ComponentAnimation*>> m_ByEntity;
    };
}
