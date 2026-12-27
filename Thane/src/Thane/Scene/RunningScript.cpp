#include "RunningScript.h"

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    static NativeScript* s_Running = nullptr;

    RunningScript::RunningScript(NativeScript* script)
        : m_Scene(script ? script->GetScene() : nullptr), m_Before(s_Running) {
        s_Running = script;

        if (m_Scene)
            m_Scene->m_ScriptDepth++;
    }

    RunningScript::~RunningScript() {
        s_Running = m_Before;

        if (m_Scene)
            m_Scene->EndScripts();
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
