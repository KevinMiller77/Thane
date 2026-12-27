#include "NativeScript.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Motion/SequenceTask.h>
#include <UI/Screen.h>
#include <Utils/Logging.h>

#include "RunningScript.h"
#include "Scene.h"

namespace Thane {
    Str( ChangeSpeed );

    LogStr( On,       " on " );
    LogStr( AskScene, "Use GetScene()->ChangeSpeed( ... )" );
    LogStr( AskOther, "Let a script that stays start it" );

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
        if (!updating)
            m_KeptMoments.clear();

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

    // Null if it would end at once. That is an error, but not while the whole scene is left, because nobody would see it
    Scene* NativeScript::GetSceneToStartIn(const char* call, const char* advice) const {
        Scene* scene = GetScene();
        if (!scene) {
            LOG_ERR("[Scripts] %s calls %s in its constructor, where it has no scene yet, so nothing happens. Use OnCreate\n", RunningScript::FindUnreadyScript().c_str(), call);
            return nullptr;
        }

        if (!m_IsRemoved)
            return scene;

        if (!scene->IsLeft())
            LOG_ERR("[Scripts] %s calls %s when it is already removed. It would end with the script at once, so nothing happens. %s\n", GetFullName().c_str(), call, advice);

        return nullptr;
    }

    // Of the whole scene, until the script ends. Keep the result only to stop earlier
    TimeHandle NativeScript::ChangeSpeed(float speed, const SpeedOptions& options) {
        Scene* scene = GetSceneToStartIn(Str::ChangeSpeed, LogStr::AskScene);
        return scene ? scene->m_Speeds.Add(speed, options, GetAsOwner()) : TimeHandle();
    }

    // The script's own, also when another one has called it. Ends with the script
    void NativeScript::RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start) {
        Scene* scene = GetSceneToStartIn(call, LogStr::AskOther);
        if (!scene)
            return;

        const RunningScript onlyThis(this);
        if (kind == TaskKind::Timer)
            WarnAboutTooManyTimers();

        TalkOwner ofTalks = scene->GetTalkOwner();
        ofTalks.Script = GetAsOwner();
        ofTalks.SecondsPlayed = &scene->m_AppSecondsPlayed;
        start(scene->m_TimedCalls, SequenceOwner { GetAsOwner(), RunningScript::GetOwners(), &scene->m_Speeds, ofTalks });
    }

    // Counting looks at all of the scene, so it waits until there can be too many
    void NativeScript::WarnAboutTooManyTimers() {
        if (m_HasWarnedAboutTimers || --m_TimersUntilCount > 0)
            return;

        const size_t running = GetScene()->m_TimedCalls.CountRunningTimers(GetAsOwner());
        m_HasWarnedAboutTimers = running >= s_MostTimers;
        if (!m_HasWarnedAboutTimers) {
            m_TimersUntilCount = s_MostTimers - running;
            return;
        }

        LOG_WRN("[Scripts] %s has more than %zu timers that are running. Does it start one in every OnUpdate? An Every is started once, such as in OnCreate\n", GetFullName().c_str(), s_MostTimers);
    }

    // Goes with the script. After a mistake the game gets one that isn't shown, so it can still fill it
    Screen& NativeScript::AddScreen(const std::string& name) {
        Scene* scene = GetScene();
        if (!scene)
            LOG_ERR("[Scripts] %s calls AddScreen in its constructor, where it has no scene yet, so the screen isn't shown. Use OnCreate\n", RunningScript::FindUnreadyScript().c_str());
        else if (!m_IsRemoved)
            return scene->m_Screens.Add(name, this);
        else if (scene->IsPlaying())
            LOG_ERR("[Scripts] %s calls AddScreen when it is already removed. The screen would go with the script at once, so it isn't shown. Use GetScene()->AddScreen( ... )\n", GetFullName().c_str());

        if (!m_ScreenNotShown)
            m_ScreenNotShown = CreateRef<Screen>();

        return *m_ScreenNotShown;
    }

    void NativeScript::RunSafely(const std::function<void()>& run) {
        if (Scene* scene = GetScene())
            scene->RunScripts({ this }, [&](NativeScript&) { run(); });
    }
}
