#pragma once

#include <string_view>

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
        explicit RunningScript(NativeScript* script, std::string_view unreadyScript = {});

        static RunningScript BlockFunctions(std::string_view unreadyScript);
        static bool RefuseUnreadyScript();
        static Ref<NativeScript*> GetOwner();

        Scene* m_Scene = nullptr;
        NativeScript* m_Before = nullptr;
        std::string_view m_UnreadyBefore;

        friend class Events;
        friend class LayerStack;
        friend class Scene;
        friend class ScriptTypes;

        template<typename Signature>
        friend class OwnedFunction;
    };
}
