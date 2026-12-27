#include "RunningScript.h"

#include <string>

#include <Utils/Logging.h>

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    static const RunningScript* s_Innermost = nullptr;

    RunningScript::RunningScript(NativeScript* script, const RunningScript* around, std::string_view unreadyScript)
        : m_Script(script), m_Scene(script ? script->GetScene() : nullptr), m_UnreadyScript(unreadyScript), m_Around(around), m_Before(s_Innermost) {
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
        return RunningScript(called, s_Innermost);
    }

    // While its constructor or destructor runs, a script can't own functions
    RunningScript RunningScript::BlockFunctions(std::string_view unreadyScript) {
        return RunningScript(nullptr, nullptr, unreadyScript);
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

    bool RunningScript::RefuseUnreadyScript() {
        for (const RunningScript* running = s_Innermost; running; running = running->m_Around) {
            if (running->m_UnreadyScript.empty())
                continue;

            LOG_ERR("[Scripts] %s gives a function in its constructor, its destructor or where a field is declared. It isn't kept, because the script doesn't run there. Use OnCreate\n", std::string(running->m_UnreadyScript).c_str());
            return true;
        }

        return false;
    }

    ScriptOwners RunningScript::GetOwners() {
        ScriptOwners owners;
        for (const RunningScript* running = s_Innermost; running; running = running->m_Around) {
            if (NativeScript* script = running->m_Script) {
                if (!script->m_AsOwner)
                    script->m_AsOwner = CreateRef<ScriptOwner>(ScriptOwner { script->m_IsRemoved ? nullptr : script, running->m_Scene });

                owners.Add(script->m_AsOwner);
            }

            if (running->m_Owners) {
                for (const Ref<ScriptOwner>& owner : running->m_Owners->GetAll())
                    owners.Add(owner);
            }
        }

        return owners;
    }
}
