#include "TaskOwner.h"

#include <Asset/AssetManager.h>
#include <Dialogue/Dialogue.h>
#include <Dialogue/Dialogues.h>
#include <Dialogue/Talk.h>

#include "SequenceTask.h"

namespace Thane {
    // A script, a scene, a layer or a state, and the app start the same things, and what they have started ends with them.
    // Empty if the owner can't start anything now. It tells why, but not to a script that goes with its scene
    TimeHandle TaskOwner::StartOwn(TaskKind kind, const char* call, const std::function<TimeHandle(TimedCalls& calls, const Ref<ScriptOwner>& script)>& start) {
        TimeHandle started;
        RunAsOwner(kind, call, [&](TimedCalls& calls, const SequenceOwner& owner) { started = start(calls, owner.Script); });

        return started;
    }

    TimeHandle TaskOwner::After(float seconds, const std::function<void()>& function, const AfterOptions& options) {
        return StartOwn(TaskKind::Timer, MotionCalls::After, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.After(seconds, function, options, script); });
    }

    TimeHandle TaskOwner::Every(float seconds, const std::function<void()>& function, const EveryOptions& options) {
        return StartOwn(TaskKind::Timer, MotionCalls::Every, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.Every(seconds, function, options, script); });
    }

    TimeHandle TaskOwner::Animate(const std::function<void(float)>& function, const AnimateOptions& options) {
        return StartOwn(TaskKind::Motion, MotionCalls::Animate, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.Animate(function, options, script); });
    }

    TimeHandle TaskOwner::MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options) {
        return StartOwn(TaskKind::Motion, MotionCalls::MoveAlong, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.MoveAlong(entity, path, options, script); });
    }

    TimeHandle TaskOwner::MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options) {
        return StartOwn(TaskKind::Motion, MotionCalls::MoveTo, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.MoveTo(entity, place, options, script); });
    }

    TimeHandle TaskOwner::Follow(const Entity& entity, const Entity& target, const FollowOptions& options) {
        return StartOwn(TaskKind::Motion, MotionCalls::Follow, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.Follow(entity, target, options, script); });
    }

    // The functions of its steps belong to this owner too, although they are given later
    Sequence TaskOwner::StartSequence(const SequenceOptions& options) {
        Sequence sequence;
        RunAsOwner(TaskKind::Sequence, MotionCalls::StartSequence, [&](TimedCalls& calls, const SequenceOwner& owner) { sequence = calls.StartSequence(options, owner); });

        return sequence;
    }

    Talk TaskOwner::StartDialogue(const std::string& name) {
        return StartDialogue(name, TalkOptions());
    }

    Talk TaskOwner::StartDialogue(const Ref<Dialogue>& dialogue) {
        return StartDialogue(dialogue, TalkOptions());
    }

    Talk TaskOwner::StartDialogue(const std::string& name, const TalkOptions& options) {
        return StartDialogue(AssetManager::Load<Dialogue>(name), options);
    }

    Talk TaskOwner::StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options) {
        Talk talk;
        RunAsOwner(TaskKind::Dialogue, MotionCalls::StartDialogue, [&](TimedCalls& calls, const SequenceOwner& owner) { talk = Dialogues::Start(dialogue, owner.OfTalks, options); });

        return talk;
    }
}
