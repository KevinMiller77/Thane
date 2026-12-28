#include "Components.h"

#include <algorithm>
#include <utility>

#include "NativeScript.h"
#include "Scene.h"

namespace Thane {
    NativeScript* NativeScriptComponent::FindRunning() const {
        const auto running = std::find_if(Scripts.begin(), Scripts.end(), [](const Slot& slot) { return slot.Instance; });
        return running != Scripts.end() ? running->Instance : nullptr;
    }

    NativeScriptComponent& NativeScriptComponent::operator=(const NativeScriptComponent& other) {
        return this == &other ? *this : *this = NativeScriptComponent(other);
    }

    // The registry moves components too, but only to a place where nothing runs any more
    NativeScriptComponent& NativeScriptComponent::operator=(NativeScriptComponent&& other) {
        if (this == &other)
            return *this;
        if (FindRunning())
            return EndScriptsAndTake(other);

        Scripts = std::move(other.Scripts);
        if (other.m_Scene)
            m_Scene = other.m_Scene;
        TellScene();

        return *this;
    }

    // In OnDestroy a script can remove its entity, or add so many that this component gets another place
    NativeScriptComponent& NativeScriptComponent::EndScriptsAndTake(NativeScriptComponent others) {
        const Entity entity = FindRunning()->GetEntity();
        m_Scene->DestroyScripts(entity);
        if (!entity.IsValid() || !entity.HasComponent<NativeScriptComponent>())
            return *this;

        NativeScriptComponent& now = entity.GetComponent<NativeScriptComponent>();
        now.Scripts = std::move(others.Scripts);
        now.TellScene();

        return now;
    }
}
