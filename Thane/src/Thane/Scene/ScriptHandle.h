#pragma once

#include "RunningScript.h"

namespace Thane {
    template<typename T>
    class ScriptHandle {
    public:
        class Call {
        public:
            T* operator->() const { return m_Script; }

        private:
            Call(T* script, NativeScript* called) : m_Running(RunningScript::AddCall(called)), m_Script(script) {}

            const RunningScript m_Running;
            T* const m_Script;

            friend class ScriptHandle;
        };

        ScriptHandle() = default;
        ScriptHandle(T* script, const Ref<ScriptOwner>& owner) : m_Script(script), m_Owner(owner) {}

        Call operator->() const { return Call(*this, m_Owner ? m_Owner->Script : nullptr); }
        operator T*() const { return m_Owner && m_Owner->Script ? m_Script : nullptr; }

    private:
        T* m_Script = nullptr;
        Ref<ScriptOwner> m_Owner;
    };
}
