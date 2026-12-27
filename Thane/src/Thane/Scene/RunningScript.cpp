#include "RunningScript.h"

#include <string>

#include <Utils/Logging.h>

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    static const RunningScript* s_Innermost = nullptr;

    RunningScript::RunningScript(NativeScript* script, const RunningScript* around, bool isCalled, std::string_view unreadyScript)
        : m_Script(script), m_Scene(script ? script->GetScene() : nullptr), m_IsCalled(isCalled), m_UnreadyScript(unreadyScript), m_Around(around), m_Before(s_Innermost) {
        s_Innermost = this;

        if (m_Scene)
            m_Scene->m_ScriptDepth++;
    }

    // A function runs as all of its owners, so none of them is deleted before it ends
    RunningScript::RunningScript(const ScriptOwners& owners)
        : m_Owners(&owners), m_Before(s_Innermost) {
        s_Innermost = this;

        for (const Ref<ScriptOwner>& owner : owners.GetAll())
            owner->ParentScene->m_ScriptDepth++;
    }

    // What the called script gives belongs to those around the call too, because it may use any of them
    RunningScript RunningScript::AddCall(NativeScript* called) {
        return RunningScript(called, s_Innermost, true);
    }

    // While its constructor or destructor runs, a script can't own functions
    RunningScript RunningScript::BlockFunctions(std::string_view unreadyScript) {
        return RunningScript(nullptr, nullptr, false, unreadyScript);
    }

    RunningScript::~RunningScript() {
        s_Innermost = m_Before;

        if (m_Scene)
            m_Scene->EndScripts();

        if (!m_Owners)
            return;

        for (const Ref<ScriptOwner>& owner : m_Owners->GetAll())
            owner->ParentScene->EndScripts();
    }

    // Empty if none of those that run is in its constructor or destructor
    std::string RunningScript::FindUnreadyScript() {
        for (const RunningScript* running = s_Innermost; running; running = running->m_Around) {
            if (!running->m_UnreadyScript.empty())
                return std::string(running->m_UnreadyScript);
        }

        return {};
    }

    bool RunningScript::RefuseUnreadyScript() {
        const std::string unready = FindUnreadyScript();
        if (unready.empty())
            return false;

        LOG_ERR("[Scripts] %s gives a function in its constructor, its destructor or where a field is declared. It isn't kept, because the script doesn't run there. Use OnCreate\n", unready.c_str());
        return true;
    }

    // Not while a function runs, because that can belong to others too
    bool RunningScript::IsInnermostOneOf(const ScriptOwners& owners) {
        return s_Innermost && s_Innermost->m_Script && owners.Has(s_Innermost->m_Script->GetAsOwner());
    }

    ScriptOwners RunningScript::GetOwners() {
        ScriptOwners owners;
        for (const RunningScript* running = s_Innermost; running; running = running->m_Around) {
            if (running->m_Script && running->m_IsCalled)
                owners.AddCalled(running->m_Script->GetAsOwner());
            else if (running->m_Script)
                owners.Add(running->m_Script->GetAsOwner());

            if (running->m_Owners)
                owners.AddAll(*running->m_Owners);
        }

        return owners;
    }
}
