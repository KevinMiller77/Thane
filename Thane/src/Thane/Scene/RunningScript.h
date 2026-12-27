#pragma once

#include <string>
#include <string_view>

#include "ScriptOwners.h"

namespace Thane {
    class RunningScript {
    public:
        ~RunningScript();

        RunningScript(const RunningScript&) = delete;
        RunningScript& operator=(const RunningScript&) = delete;

    private:
        explicit RunningScript(NativeScript* script, const RunningScript* around = nullptr, bool isCalled = false, std::string_view unreadyScript = {});
        explicit RunningScript(const ScriptOwners& owners);

        static RunningScript AddCall(NativeScript* called);
        static RunningScript BlockFunctions(std::string_view unreadyScript);

        static std::string FindUnreadyScript();
        static bool RefuseUnreadyScript();
        static bool IsInnermostOneOf(const ScriptOwners& owners);
        static ScriptOwners GetOwners();

        NativeScript* m_Script = nullptr;
        Scene* m_Scene = nullptr;
        const ScriptOwners* m_Owners = nullptr;
        bool m_IsCalled = false;
        std::string_view m_UnreadyScript;

        const RunningScript* m_Around = nullptr;
        const RunningScript* m_Before = nullptr;

        friend class Events;
        friend class Layer;
        friend class LayerStack;
        friend class NativeScript;
        friend class Scene;
        friend class ScriptTypes;
        friend class Sequence;

        template<typename Signature>
        friend class OwnedFunction;

        template<typename T>
        friend class ScriptHandle;
    };
}
