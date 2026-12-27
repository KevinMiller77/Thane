#include "FieldChange.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "FieldChanges.h"

namespace Thane {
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

        return true;
    }

    // After the delay, so until then another change of the same field goes on
    bool ComponentChange::Begin() {
        const Ref<FieldChanges> changes = m_FieldChanges.lock();
        if (!changes || !HasComponent())
            return false;

        changes->TakeOver(*this);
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

    void FieldChanges::Remove(ComponentChange& change) {
        const auto found = m_ByEntity.find(change.GetEntity().GetID());
        if (found == m_ByEntity.end())
            return;

        std::erase(found->second, &change);
        if (found->second.empty())
            m_ByEntity.erase(found);
    }
}
