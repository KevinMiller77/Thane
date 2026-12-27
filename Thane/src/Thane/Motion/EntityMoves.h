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
        void Stop(const Entity& entity);
        void StopAll();

        void BeginStep(float dt);
        void EndStep(float dt);

        bool IsMoving(const Entity& entity) const;
        bool IsCarriedBy(const Entity& entity, const Entity& carrier) const;

    private:
        void RemoveEnded();
        void RunInOrder(const Ref<EntityMove>& move, float dt);
        Ref<EntityMove> Find(const Entity& entity) const;

        std::vector<Ref<EntityMove>> m_Moves;
        std::unordered_map<uint32_t, Ref<EntityMove>> m_ByEntity;
        uint32_t m_Step = 0;
    };
}
