#pragma once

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
        void EndStep();

    private:
        void RemoveEnded();

        std::vector<Ref<EntityMove>> m_Moves;
    };
}
