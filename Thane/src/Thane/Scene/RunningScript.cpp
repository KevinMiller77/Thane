#include "RunningScript.h"

#include <string>

#include <Utils/Logging.h>

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    static NativeScript* s_Running = nullptr;
    static std::string_view s_Unready;

    RunningScript::RunningScript(NativeScript* script, std::string_view unreadyScript)
        : m_Scene(script ? script->GetScene() : nullptr), m_Before(s_Running), m_UnreadyBefore(s_Unready) {
        s_Running = script;
        s_Unready = unreadyScript;

        if (m_Scene)
            m_Scene->m_ScriptDepth++;
    }

    // While its constructor or destructor runs, a script can't own functions
    RunningScript RunningScript::BlockFunctions(std::string_view unreadyScript) {
        return RunningScript(nullptr, unreadyScript);
    }

    RunningScript::~RunningScript() {
        s_Running = m_Before;
        s_Unready = m_UnreadyBefore;

        if (m_Scene)
            m_Scene->EndScripts();
    }

    bool RunningScript::RefuseUnreadyScript() {
        if (s_Unready.empty())
            return false;

        LOG_ERR("[Scripts] %s gives a function in its constructor, its destructor or where a field is declared. It isn't kept, because the script doesn't run there. Use OnCreate\n", std::string(s_Unready).c_str());
        return true;
    }

    // Null once the script is removed
    Ref<NativeScript*> RunningScript::GetOwner() {
        if (!s_Running)
            return nullptr;

        Ref<NativeScript*>& owner = s_Running->m_AsOwner;
        if (!owner)
            owner = CreateRef<NativeScript*>(s_Running->m_IsRemoved ? nullptr : s_Running);

        return owner;
    }
}
