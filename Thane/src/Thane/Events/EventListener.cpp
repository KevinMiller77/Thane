#include "EventListener.h"

#include <Scene/NativeScript.h>

namespace Thane {
    // A script in its constructor doesn't know yet that it is one, so its type says it
    void LifelongListener::Hear(const std::function<void()>& run) {
        if (m_Script) {
            if (m_Script->m_Start == ScriptStart::Done)
                m_Script->RunSafely(run);
        } else if (!dynamic_cast<NativeScript*>(this)) {
            run();
        }
    }
}
