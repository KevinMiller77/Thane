#include "FieldChange.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Scene/Components.h>
#include <Utils/Logging.h>

#include "EntityMoves.h"
#include "FieldChanges.h"

namespace Thane {
    LogStr( The,      "the " );
    LogStr( Of,       " of " );
    LogStr( NoEntity, "an entity that isn't there" );

    ComponentChange::ComponentChange(const Entity& entity, const AnimateOptions& options, const Ref<ScriptOwner>& owner)
        : ValueChange(options, owner), m_Entity(entity) {
        if (entity.IsValid())
            m_FieldChanges = entity.GetScene()->GetFieldChanges();
    }

    bool ComponentChange::CanStart() const {
        if (!m_Entity.IsValid()) {
            LOG_ERR("[Motion] Change is given an entity that isn't there, so nothing is started\n");
            return false;
        }

        if (!HasComponent()) {
            LOG_ERR("[Motion] %s has no %s that Change could change, so nothing is started. For a field from a base, cast it to one of the component: static_cast<float Component::*>( &Component::Field )\n", m_Entity.GetName().c_str(), GetComponentName().c_str());
            return false;
        }

        return !RefusesToMoveMover();
    }

    bool ComponentChange::RefusesToMoveMover() const {
        if (!ChangesTranslation() || !m_Entity.HasComponent<MoverComponent2D>())
            return false;

        LOG_ERR("[Motion] %s has a mover, and Change would take it through walls, so it isn't moved. Set the Velocity of its MoverComponent2D\n", m_Entity.GetName().c_str());
        return true;
    }

    bool ComponentChange::IsGone() const {
        return m_FieldChanges.expired() || !HasComponent();
    }

    std::string ComponentChange::GetTarget() const {
        return LogStr::The + GetComponentName() + LogStr::Of + (m_Entity.IsValid() ? m_Entity.GetName() : LogStr::NoEntity);
    }

    // Asked again on the way, because what it needs can go and a mover can be added
    bool ComponentChange::CanShow() const {
        return !IsGone() && !RefusesToMoveMover();
    }

    void ComponentChange::ReportThatItCannotTurn() {
        LOG_ERR("[Motion] ShortestTurn is given to Change for a field that isn't an angle, so it is left out. It is for a float and for vectors of them\n");
    }

    // After the delay, so until then another change of the same field goes on
    bool ComponentChange::Begin() {
        const Ref<FieldChanges> changes = m_FieldChanges.lock();
        if (!changes || !CanShow())
            return false;

        changes->TakeOver(*this);
        if (ChangesTranslation())
            m_Entity.GetScene()->GetEntityMoves().Stop(m_Entity);

        ShowStart();

        return true;
    }

    void ComponentChange::LetGoOfFunctions() {
        ValueChange::LetGoOfFunctions();
        if (const Ref<FieldChanges> changes = m_FieldChanges.lock())
            changes->Remove(*this);
    }

    // One field has one change. The old one ends without OnDone, and the new one goes on from where the value is
    void FieldChanges::TakeOver(ComponentChange& next) {
        std::vector<ComponentChange*>& changes = m_ByEntity[next.GetEntity().GetID()];
        for (ComponentChange* change : changes) {
            if (change->HasSameField(next))
                change->Stop();
        }

        changes.push_back(&next);
    }

    // Something else moves it now
    void FieldChanges::StopMoving(const Entity& entity) {
        const auto found = m_ByEntity.find(entity.GetID());
        if (found == m_ByEntity.end())
            return;

        for (ComponentChange* change : found->second) {
            if (change->ChangesTranslation())
                change->Stop();
        }
    }

    void FieldChanges::Remove(ComponentChange& change) {
        const auto found = m_ByEntity.find(change.GetEntity().GetID());
        if (found == m_ByEntity.end())
            return;

        std::erase(found->second, &change);
        if (found->second.empty())
            m_ByEntity.erase(found);
    }

    // Also when the change is one of a parent, because then it is taken along
    bool FieldChanges::IsMoving(const Entity& entity) const {
        for (Entity moved = entity; moved; moved = moved.GetParent()) {
            const auto found = m_ByEntity.find(moved.GetID());
            if (found != m_ByEntity.end() && std::any_of(found->second.begin(), found->second.end(), [](const ComponentChange* change) { return change->ChangesTransform() && change->IsRunning(); }))
                return true;
        }

        return false;
    }
}
