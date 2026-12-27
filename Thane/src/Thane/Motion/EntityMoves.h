#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <Core/Ref.h>

#include "EntityMove.h"

namespace Thane {
    class EntityMoves {
    public:
        EntityMoves() = default;
        ~EntityMoves() { StopAll(); }

        EntityMoves(const EntityMoves&) = delete;
        EntityMoves& operator=(const EntityMoves&) = delete;

        void Add(const Ref<EntityMove>& move);
        void StopAll();

        void BeginStep(float dt);
        void EndStep(float dt);

        bool IsMoving(const Entity& entity) const;

    private:
        void RemoveEnded();

        std::vector<Ref<EntityMove>> m_Moves;
        std::unordered_map<uint32_t, Ref<EntityMove>> m_ByEntity;
    };
}
