#include "NativeScript.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "RunningScript.h"
#include "Scene.h"

namespace Thane {
    LogStr( On, " on " );

    NativeScript::~NativeScript() {
        if (m_AsOwner)
            m_AsOwner->Script = nullptr;
    }

    const Ref<ScriptOwner>& NativeScript::GetAsOwner() {
        if (!m_AsOwner)
            m_AsOwner = CreateRef<ScriptOwner>(ScriptOwner { this, GetScene(), m_IsRemoved ? GetFullName() : "" });

        return m_AsOwner;
    }

    // Only the type when the script has removed its entity and still runs
    std::string NativeScript::GetFullName() const {
        const std::string type(m_TypeName);
        return GetEntity().IsValid() ? type + LogStr::On + GetEntity().GetName() : type;
    }

    void NativeScript::SetUpdating(bool updating) {
        m_IsUpdating = updating;

        if (Scene* scene = GetScene())
            scene->ListUpdates(*this);
    }

    Listener NativeScript::KeepListener(Listener listener) {
        auto stopped = std::remove_if(m_Listeners.begin(), m_Listeners.end(), [](const Listener& kept) { return !kept.IsListening(); });
        m_Listeners.erase(stopped, m_Listeners.end());

        Listener handle = listener.GetHandle();
        m_Listeners.push_back(std::move(listener));

        return handle;
    }

    // Of the whole scene, until the script ends. Keep the result only to stop earlier. While the whole scene is left, nobody would see it
    TimeHandle NativeScript::ChangeSpeed(float speed, const SpeedOptions& options) {
        Scene* scene = GetScene();
        if (!scene) {
            LOG_ERR("[Scripts] %s calls ChangeSpeed in its constructor, where it has no scene yet, so nothing changes. Use OnCreate\n", RunningScript::FindUnreadyScript().c_str());
            return {};
        }

        if (!m_IsRemoved)
            return scene->m_Speeds.Add(speed, options, GetAsOwner());

        if (scene->m_Playing)
            LOG_ERR("[Scripts] %s calls ChangeSpeed when it is already removed. The speed would end with the script at once, so nothing changes. Use GetScene()->ChangeSpeed( ... )\n", GetFullName().c_str());

        return {};
    }

    void NativeScript::RunSafely(const std::function<void()>& run) {
        if (Scene* scene = GetScene())
            scene->RunScripts({ this }, [&](NativeScript&) { run(); });
    }
}
