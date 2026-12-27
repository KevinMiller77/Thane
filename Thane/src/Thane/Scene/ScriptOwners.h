#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>

namespace Thane {
    class NativeScript;
    class Scene;

    struct ScriptOwner {
        NativeScript* Script = nullptr;
        Scene* ParentScene = nullptr;

        std::string NameWhenGone;
        std::vector<Ref<ScriptOwner>> WarnedAbout;

        bool IsThere() const;
    };

    class ScriptOwners {
    public:
        void Add(const Ref<ScriptOwner>& owner);
        void AddCalled(const Ref<ScriptOwner>& owner);
        void AddAll(const ScriptOwners& others);

        bool HasAllOf(const ScriptOwners& others) const;
        bool AreAllThere() const;
        void WarnThatOneIsGone() const;

        const std::vector<Ref<ScriptOwner>>& GetAll() const { return m_Owners; }

    private:
        std::vector<Ref<ScriptOwner>> m_Owners;
        size_t m_CalledCount = 0;
    };
}
