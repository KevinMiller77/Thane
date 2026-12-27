#include "EntityMoves.h"

#include <algorithm>
#include <utility>

namespace Thane {
    // An entity has one move. The old one ends without OnDone
    void EntityMoves::Add(const Ref<EntityMove>& move) {
        Ref<EntityMove>& ofEntity = m_ByEntity[move->GetEntity().GetID()];
        if (ofEntity)
            ofEntity->Stop();

        ofEntity = move;
        m_Moves.push_back(move);
        move->Begin();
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
            if (Find(move->GetEntity()) == move)
                m_ByEntity.erase(move->GetEntity().GetID());

            move->Stop();
            move->LetGoOfFunctions();
        }
    }

    // After the scripts, which can still start and stop them, and before the physics
    void EntityMoves::BeginStep(float dt) {
        RemoveEnded();
        m_Step++;
        for (const Ref<EntityMove>& move : std::vector<Ref<EntityMove>>(m_Moves))
            RunAfterCarriers(move, dt);
    }

    // What carries it moves first: a ship before those that walk along a path on it, and a parent before its child
    void EntityMoves::RunAfterCarriers(const Ref<EntityMove>& move, float dt) {
        if (!move->IsRunning() || !move->GetEntity().IsValid() || !move->TakeTurn(m_Step))
            return;

        for (const Entity& first : { move->GetCarrier(), move->GetEntity().GetParent() }) {
            for (Entity carrier = first; carrier.IsValid(); carrier = carrier.GetParent()) {
                if (const Ref<EntityMove> ofCarrier = Find(carrier))
                    RunAfterCarriers(ofCarrier, dt);
            }
        }

        if (move->IsRunning() && move->GetEntity().IsValid())
            move->BeginStep(dt);
    }

    Ref<EntityMove> EntityMoves::Find(const Entity& entity) const {
        const auto ofEntity = m_ByEntity.find(entity.GetID());
        return ofEntity != m_ByEntity.end() ? ofEntity->second : nullptr;
    }

    // The functions of one can stop another one or remove its entity.
    // What a contact or OnBlocked has started in this step hasn't begun yet
    void EntityMoves::EndStep(float dt) {
        for (const Ref<EntityMove>& move : std::vector<Ref<EntityMove>>(m_Moves)) {
            if (move->HasHadTurn(m_Step) && move->IsRunning() && move->GetEntity().IsValid())
                move->EndStep(dt);
        }
    }

    // Also when its parent is, because then it is taken along
    bool EntityMoves::IsMoving(const Entity& entity) const {
        for (Entity moved = entity; moved; moved = moved.GetParent()) {
            const Ref<EntityMove> move = Find(moved);
            if (move && move->IsRunning())
                return true;
        }

        return false;
    }

    // By its parents, by whose path it goes along, and by what carries those
    bool EntityMoves::IsCarriedBy(const Entity& entity, const Entity& carrier) const {
        std::vector<Entity> found = { entity };
        for (size_t i = 0; i < found.size(); i++) {
            for (Entity part = found[i]; part.IsValid(); part = part.GetParent()) {
                if (part == carrier)
                    return true;

                const Ref<EntityMove> move = Find(part);
                const Entity next = move && move->IsRunning() ? move->GetCarrier() : Entity();
                if (next && std::find(found.begin(), found.end(), next) == found.end())
                    found.push_back(next);
            }
        }

        return false;
    }
}
