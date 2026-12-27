#include "Layer.h"

#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogues.h>
#include <Dialogue/RunningTalk.h>
#include <Motion/SequenceTask.h>
#include <Scene/RunningScript.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( After         );
    Str( Every         );
    Str( Animate       );
    Str( StartSequence );
    Str( AddQuestion   );
    Str( StartDialogue );

    void Layer::RunAttach() {
        m_IsOn = true;
        OnAttach();
    }

    void Layer::RunDetach() {
        m_IsOn = false;
        m_WasOn = true;
        m_TimedCalls.StopAll();
        Dialogues::ForgetQuestionsOf(this);
        Dialogues::NoteOwnerGone(this);
        OnDetach();
    }

    void Layer::StartFrame() {
        m_TimedCalls.StartFrame();
    }

    // Another layer can have popped this one in the same frame
    void Layer::RunFixedUpdate(float dt) {
        if (m_IsOn)
            OnFixedUpdate(dt);
    }

    // A timer can pop its own layer, and then there is nothing left to update
    void Layer::RunUpdate(float ts) {
        m_SecondsPlayed += ts;
        m_TimedCalls.Update(ts, ts);
        if (m_IsOn)
            OnUpdate(ts);
    }

    void Layer::RunUpdateInPause(float ts) {
        m_TimedCalls.UpdateInPause(ts);
    }

    bool Layer::IsOnOrReport(const char* call) const {
        if (m_IsOn)
            return true;

        if (m_WasOn)
            LOG_ERR("[App] %s calls %s when it is already popped. It would end at once, so nothing happens\n", name.c_str(), call);
        else
            LOG_ERR("[App] %s calls %s before it is on, such as in its constructor, so nothing happens. Use OnAttach\n", name.c_str(), call);

        return false;
    }

    // The layer's own, also when a script has called it. Ends when the layer is popped
    TimeHandle Layer::StartOwn(const char* call, const std::function<TimeHandle(TimedCalls&)>& start) {
        const RunningScript noScript(nullptr);
        return IsOnOrReport(call) ? start(m_TimedCalls) : TimeHandle();
    }

    TimeHandle Layer::After(float seconds, const std::function<void()>& function, const AfterOptions& options) {
        return StartOwn(Str::After, [&](TimedCalls& calls) { return calls.After(seconds, function, options); });
    }

    TimeHandle Layer::Every(float seconds, const std::function<void()>& function, const EveryOptions& options) {
        return StartOwn(Str::Every, [&](TimedCalls& calls) { return calls.Every(seconds, function, options); });
    }

    TimeHandle Layer::Animate(const std::function<void(float)>& function, const AnimateOptions& options) {
        return StartOwn(Str::Animate, [&](TimedCalls& calls) { return calls.Animate(function, options); });
    }

    TimeHandle Layer::MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options) {
        return StartOwn(MotionCalls::MoveAlong, [&](TimedCalls& calls) { return calls.MoveAlong(entity, path, options); });
    }

    TimeHandle Layer::MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options) {
        return StartOwn(MotionCalls::MoveTo, [&](TimedCalls& calls) { return calls.MoveTo(entity, place, options); });
    }

    TimeHandle Layer::Follow(const Entity& entity, const Entity& target, const FollowOptions& options) {
        return StartOwn(MotionCalls::Follow, [&](TimedCalls& calls) { return calls.Follow(entity, target, options); });
    }

    // The functions of its steps belong to no script either, although they are given later
    Sequence Layer::StartSequence(const SequenceOptions& options) {
        Sequence sequence;
        StartOwn(Str::StartSequence, [&](TimedCalls& calls) { return sequence = calls.StartSequence(options, SequenceOwner { .OfFunctions = ScriptOwners() }); });

        return sequence;
    }

    // As Dialogues::AddQuestion, but it ends when the layer is popped
    void Layer::AddQuestion(const std::string& name, const std::function<Variables::Value(const Talk& talk)>& question) {
        const RunningScript noScript(nullptr);
        if (IsOnOrReport(Str::AddQuestion))
            Dialogues::AddQuestionOf(this, name, question);
    }

    // Variables of a scene are those of the active one
    Talk Layer::StartDialogue(const std::string& name, const TalkOptions& options) {
        const RunningScript noScript(nullptr);
        return IsOnOrReport(Str::StartDialogue) ? Dialogues::Start(name, { .Object = this, .SecondsPlayed = &m_SecondsPlayed }, options) : Talk();
    }

    Talk Layer::StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options) {
        const RunningScript noScript(nullptr);
        return IsOnOrReport(Str::StartDialogue) ? Dialogues::Start(dialogue, { .Object = this, .SecondsPlayed = &m_SecondsPlayed }, options) : Talk();
    }
}
