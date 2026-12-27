#pragma once

#include <functional>

#include <Thane.h>

class PlayedScript {
public:
    PlayedScript() {
        m_Entity.AddComponent<Thane::NativeScriptComponent>().Bind<Script>();
        m_Scene->OnPlay();
        m_Scene->OnFixedUpdateRuntime(0.25f);
    }

    void Run(const std::function<void()>& run) { m_Entity.GetScript<Script>()->Run(run); }
    void Remove() { m_Scene->RemoveEntity(m_Entity); }

private:
    class Script : public Thane::NativeScript {
    public:
        void Run(const std::function<void()>& run) { run(); }
    };

    Ref<Thane::Scene> m_Scene = CreateRef<Thane::Scene>(Thane::RenderPassSpecification());
    Thane::Entity m_Entity = m_Scene->CreateEntity();
};
