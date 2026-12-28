#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <Core/Ref.h>
#include <entt/entt.hpp>

namespace Thane {
    class ComponentSnapshot {
    public:
        template<typename View>
        void TakeAndFindChanged(const View& view, std::vector<entt::entity>& changed) {
            TakeAndFindChanged(view.data(), view.raw(), view.size(), sizeof(*view.raw()), changed);
        }

        template<typename View>
        void TakeAndFindAddedOrRemoved(const View& view, std::vector<entt::entity>& changed) {
            TakeAndFindChanged(view.data(), nullptr, view.size(), 0, changed);
        }

    private:
        void TakeAndFindChanged(const entt::entity* entities, const void* components, size_t count, size_t size, std::vector<entt::entity>& changed);

        std::vector<entt::entity> m_Entities;
        Scope<uint8_t[]> m_Bytes;
    };
}
