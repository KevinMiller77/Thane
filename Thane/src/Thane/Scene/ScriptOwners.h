#pragma once

#include <vector>

#include <Core/Ref.h>

namespace Thane {
    class NativeScript;
    class Scene;

    struct ScriptOwner {
        NativeScript* Script = nullptr;
        Scene* ParentScene = nullptr;

        bool IsThere() const;
    };

    class ScriptOwners {
    public:
        void Add(const Ref<ScriptOwner>& owner);
        bool AreAllThere() const;

        const std::vector<Ref<ScriptOwner>>& GetAll() const { return m_Owners; }

    private:
        std::vector<Ref<ScriptOwner>> m_Owners;
    };
}
