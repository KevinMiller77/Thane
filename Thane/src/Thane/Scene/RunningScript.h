#pragma once

#include <Core/Ref.h>

namespace Thane {
    class NativeScript;
    class Scene;

    class RunningScript {
    public:
        ~RunningScript();

        RunningScript(const RunningScript&) = delete;
        RunningScript& operator=(const RunningScript&) = delete;

    private:
        explicit RunningScript(NativeScript* script);

        static Ref<NativeScript*> GetOwner();

        Scene* m_Scene = nullptr;
        NativeScript* m_Before = nullptr;

        friend class Events;
        friend class LayerStack;
        friend class Scene;

        template<typename Signature>
        friend class OwnedFunction;
    };
}
