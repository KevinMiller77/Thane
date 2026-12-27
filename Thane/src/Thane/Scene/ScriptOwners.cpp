#include "ScriptOwners.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    LogStr( AskBefore,  "If it was only asked for a value, ask for that on a line before" );
    LogStr( KeepCaller, "Keep it, or let the other one do this when it hears an event" );

    static bool IsOwnerThere(const Ref<ScriptOwner>& owner) {
        return owner->IsThere();
    }

    // A removed script can still be found until every OnDestroy of its entity has run, but owns nothing any more
    bool ScriptOwner::IsThere() const {
        return Script && !Script->m_IsRemoved;
    }

    void ScriptOwners::Add(const Ref<ScriptOwner>& owner) {
        if (std::find(m_Owners.begin(), m_Owners.end(), owner) == m_Owners.end())
            m_Owners.push_back(owner);
    }

    // Those called through GetScript come first, the innermost at the front
    void ScriptOwners::AddCalled(const Ref<ScriptOwner>& owner) {
        Add(owner);
        m_CalledCount = m_Owners.size();
    }

    void ScriptOwners::AddAll(const ScriptOwners& others) {
        for (size_t i = 0; i < others.m_Owners.size(); i++) {
            if (i < others.m_CalledCount)
                AddCalled(others.m_Owners[i]);
            else
                Add(others.m_Owners[i]);
        }
    }

    bool ScriptOwners::HasAllOf(const ScriptOwners& others) const {
        return std::all_of(others.m_Owners.begin(), others.m_Owners.end(), [&](const Ref<ScriptOwner>& owner) {
            return std::find(m_Owners.begin(), m_Owners.end(), owner) != m_Owners.end();
        });
    }

    bool ScriptOwners::AreAllThere() const {
        return std::all_of(m_Owners.begin(), m_Owners.end(), IsOwnerThere);
    }

    // Once none of the called scripts is there, nobody expects the function to go on
    void ScriptOwners::WarnThatOneIsGone() const {
        const auto lastCalled = m_Owners.begin() + m_CalledCount;
        const auto called = std::find_if(m_Owners.begin(), lastCalled, IsOwnerThere);
        const auto gone = std::find_if_not(m_Owners.begin(), m_Owners.end(), IsOwnerThere);
        if (called == lastCalled || gone == m_Owners.end() || !(*called)->ParentScene->m_Playing)
            return;

        std::vector<Ref<ScriptOwner>>& warnedAbout = (*gone)->WarnedAbout;
        if (std::find(warnedAbout.begin(), warnedAbout.end(), *called) != warnedAbout.end())
            return;

        warnedAbout.push_back(*called);
        const std::string& goneName = (*gone)->NameWhenGone;
        const char* advice = gone == m_Owners.begin() ? LogStr::AskBefore : LogStr::KeepCaller;
        LOG_WRN("[Scripts] What belongs to both %s and %s isn't called any more, because %s is gone. They own it together, because one called the other or both were called in one line. %s\n",
            goneName.c_str(), (*called)->Script->GetFullName().c_str(), goneName.c_str(), advice);
    }
}
