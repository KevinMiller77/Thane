#include "ComponentSnapshot.h"

#include <algorithm>
#include <cstring>
#include <memory>

namespace Thane {
    static constexpr size_t s_BlockSize = 64;

    static bool HaveSameBytes(const void* first, const void* second, size_t size) {
        return size == 0 || std::memcmp(first, second, size) == 0;
    }

    // Compares the memory of all components of one kind, because asking the registry for each entity takes a hundred times as long.
    // Bytes without a meaning can differ too, so one that is found may be the same after all. One that has changed is always found
    void ComponentSnapshot::TakeAndFindChanged(const entt::entity* entities, const void* components, size_t count, size_t size, std::vector<entt::entity>& changed) {
        const uint8_t* bytes = (const uint8_t*)components;
        const auto isSameFrom = [&](size_t first, size_t length) {
            return HaveSameBytes(entities + first, m_Entities.data() + first, length * sizeof(entt::entity)) && HaveSameBytes(bytes + first * size, m_Bytes.get() + first * size, length * size);
        };

        const bool hasSameCount = count == m_Entities.size();
        if (hasSameCount && isSameFrom(0, count))
            return;

        const size_t inBoth = std::min(count, m_Entities.size());
        for (size_t block = 0; block < inBoth; block += s_BlockSize) {
            const size_t length = std::min(s_BlockSize, inBoth - block);
            if (isSameFrom(block, length))
                continue;

            for (size_t i = block; i < block + length; i++) {
                if (isSameFrom(i, 1))
                    continue;

                changed.push_back(entities[i]);
                if (m_Entities[i] != entities[i])
                    changed.push_back(m_Entities[i]);
            }
        }

        changed.insert(changed.end(), entities + inBoth, entities + count);
        changed.insert(changed.end(), m_Entities.begin() + inBoth, m_Entities.end());

        m_Entities.assign(entities, entities + count);
        if (!hasSameCount)
            m_Bytes = std::make_unique_for_overwrite<uint8_t[]>(count * size);
        if (count * size > 0)
            std::memcpy(m_Bytes.get(), bytes, count * size);
    }
}
