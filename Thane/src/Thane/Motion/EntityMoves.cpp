#include "EntityMoves.h"

#include <utility>

namespace Thane {
    // An entity has one move. The old one ends without OnDone
    void EntityMoves::Add(const Ref<EntityMove>& move) {
        Ref<EntityMove>& ofEntity = m_ByEntity[move->GetEntity().GetID()];
        if (ofEntity)
            ofEntity->Stop();

        ofEntity = move;
        m_Moves.push_back(move);
    }

    void EntityMoves::StopAll() {
        m_ByEntity.clear();
        for (const Ref<EntityMove>& move : std::exchange(m_Moves, {})) {
            move->Stop();
            move->LetGoOfFunctions();
        }
    }

    // Out of the list first, because what a function has captured can start something when it goes
    void EntityMoves::RemoveEnded() {
        std::vector<Ref<EntityMove>> ended;
        std::erase_if(m_Moves, [&](const Ref<EntityMove>& move) {
            if (move->IsRunning() && move->GetEntity().IsValid())
                return false;

            ended.push_back(move);
            return true;
        });

        for (const Ref<EntityMove>& move : ended) {
            const auto ofEntity = m_ByEntity.find(move->GetEntity().GetID());
            if (ofEntity != m_ByEntity.end() && ofEntity->second == move)
                m_ByEntity.erase(ofEntity);

            move->Stop();
            move->LetGoOfFunctions();
        }
    }

    // After the scripts, which can still start and stop them, and before the physics
    void EntityMoves::BeginStep(float dt) {
        RemoveEnded();
        for (const Ref<EntityMove>& move : m_Moves)
            move->BeginStep(dt);
    }

    // The functions of one can stop another one or remove its entity
    void EntityMoves::EndStep(float dt) {
        for (const Ref<EntityMove>& move : std::vector<Ref<EntityMove>>(m_Moves)) {
            if (move->IsRunning() && move->GetEntity().IsValid())
                move->EndStep(dt);
        }
    }

    // Also when its parent is, because then it is taken along
    bool EntityMoves::IsMoving(const Entity& entity) const {
        for (Entity moved = entity; moved; moved = moved.GetParent()) {
            const auto ofEntity = m_ByEntity.find(moved.GetID());
            if (ofEntity != m_ByEntity.end() && ofEntity->second->IsRunning())
                return true;
        }

        return false;
    }
}
