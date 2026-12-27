#include "ScriptOwners.h"

#include <algorithm>

#include "NativeScript.h"

namespace Thane {
    // A removed script can still be found until every OnDestroy of its entity has run, but owns nothing any more
    bool ScriptOwner::IsThere() const {
        return Script && !Script->m_IsRemoved;
    }

    void ScriptOwners::Add(const Ref<ScriptOwner>& owner) {
        if (std::find(m_Owners.begin(), m_Owners.end(), owner) == m_Owners.end())
            m_Owners.push_back(owner);
    }

    bool ScriptOwners::AreAllThere() const {
        return std::all_of(m_Owners.begin(), m_Owners.end(), [](const Ref<ScriptOwner>& owner) { return owner->IsThere(); });
    }
}
