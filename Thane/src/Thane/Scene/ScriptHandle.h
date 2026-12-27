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
        ScriptHandle(T* script, NativeScript* called) : m_Script(script), m_Called(called) {}

        Call operator->() const { return Call(m_Script, m_Called); }
        operator T*() const { return m_Script; }

    private:
        T* m_Script = nullptr;
        NativeScript* m_Called = nullptr;
    };
}
