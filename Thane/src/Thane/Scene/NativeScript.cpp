#include "NativeScript.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogues.h>
#include <Dialogue/RunningTalk.h>
#include <Motion/SequenceTask.h>
#include <UI/Screen.h>
#include <Utils/Logging.h>

#include "RunningScript.h"
#include "Scene.h"

namespace Thane {
    Str( ChangeSpeed   );
    Str( After         );
    Str( Every         );
    Str( Animate       );
    Str( StartSequence );
    Str( StartDialogue );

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

        if (!scene->m_IsLeft)
            LOG_ERR("[Scripts] %s calls %s when it is already removed. It would end with the script at once, so nothing happens. %s\n", GetFullName().c_str(), call, advice);

        return nullptr;
    }

    // Of the whole scene, until the script ends. Keep the result only to stop earlier
    TimeHandle NativeScript::ChangeSpeed(float speed, const SpeedOptions& options) {
        Scene* scene = GetSceneToStartIn(Str::ChangeSpeed, LogStr::AskScene);
        return scene ? scene->m_Speeds.Add(speed, options, GetAsOwner()) : TimeHandle();
    }

    // The script's own, also when another one has called it. Ends with the script
    TimeHandle NativeScript::StartOwn(const char* call, const std::function<TimeHandle(TimedCalls&)>& start) {
        Scene* scene = GetSceneToStartIn(call, LogStr::AskOther);
        if (!scene)
            return {};

        const RunningScript onlyThis(this);

        return start(scene->m_TimedCalls);
    }

    TimeHandle NativeScript::After(float seconds, const std::function<void()>& function, const AfterOptions& options) {
        return StartOwn(Str::After, [&](TimedCalls& calls) {
            WarnAboutTooManyTimers();
            return calls.After(seconds, function, options, GetAsOwner());
        });
    }

    TimeHandle NativeScript::Every(float seconds, const std::function<void()>& function, const EveryOptions& options) {
        return StartOwn(Str::Every, [&](TimedCalls& calls) {
            WarnAboutTooManyTimers();
            return calls.Every(seconds, function, options, GetAsOwner());
        });
    }

    TimeHandle NativeScript::Animate(const std::function<void(float)>& function, const AnimateOptions& options) {
        return StartOwn(Str::Animate, [&](TimedCalls& calls) { return calls.Animate(function, options, GetAsOwner()); });
    }

    TimeHandle NativeScript::MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options) {
        return StartOwn(MotionCalls::MoveAlong, [&](TimedCalls& calls) { return calls.MoveAlong(entity, path, options, GetAsOwner()); });
    }

    TimeHandle NativeScript::MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options) {
        return StartOwn(MotionCalls::MoveTo, [&](TimedCalls& calls) { return calls.MoveTo(entity, place, options, GetAsOwner()); });
    }

    TimeHandle NativeScript::Follow(const Entity& entity, const Entity& target, const FollowOptions& options) {
        return StartOwn(MotionCalls::Follow, [&](TimedCalls& calls) { return calls.Follow(entity, target, options, GetAsOwner()); });
    }

    // The functions of its steps belong to this script too, although they are given later
    Sequence NativeScript::StartSequence(const SequenceOptions& options) {
        Sequence sequence;
        StartOwn(Str::StartSequence, [&](TimedCalls& calls) {
            return sequence = calls.StartSequence(options, SequenceOwner { GetAsOwner(), RunningScript::GetOwners(), &GetScene()->m_Speeds });
        });

        return sequence;
    }

    Talk NativeScript::StartDialogue(const std::string& name, const TalkOptions& options) {
        Scene* scene = GetSceneToStartIn(Str::StartDialogue, LogStr::AskOther);
        const RunningScript onlyThis(this);

        return scene ? Dialogues::Start(name, { scene, GetAsOwner(), scene->GetName(), &scene->m_SecondsPlayed }, options) : Talk();
    }

    Talk NativeScript::StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options) {
        Scene* scene = GetSceneToStartIn(Str::StartDialogue, LogStr::AskOther);
        const RunningScript onlyThis(this);

        return scene ? Dialogues::Start(dialogue, { scene, GetAsOwner(), scene->GetName(), &scene->m_SecondsPlayed }, options) : Talk();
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
        else if (scene->m_Playing)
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
