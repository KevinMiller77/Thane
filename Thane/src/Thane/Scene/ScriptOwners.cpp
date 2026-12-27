#include "ScriptOwners.h"

#include <algorithm>

namespace Thane {
    void ScriptOwners::Add(const Ref<ScriptOwner>& owner) {
        if (std::find(m_Owners.begin(), m_Owners.end(), owner) == m_Owners.end())
            m_Owners.push_back(owner);
    }

    bool ScriptOwners::AreAllThere() const {
        return std::all_of(m_Owners.begin(), m_Owners.end(), [](const Ref<ScriptOwner>& owner) { return owner->Script; });
    }
}
