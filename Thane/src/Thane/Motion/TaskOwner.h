#pragma once

#include <functional>
#include <string>
#include <type_traits>

#include <Core/Ref.h>
#include <Math/Math.h>
#include <UI/AnimatedField.h>

#include "MotionCalls.h"
#include "TimedCalls.h"

namespace Thane {
    class Dialogue;
    class Talk;
    struct ScriptOwner;
    struct TalkOptions;

    enum class TaskKind { Timer, Motion, Sequence, Dialogue };

    class TaskOwner {
    public:
        TimeHandle After(float seconds, const std::function<void()>& function, const AfterOptions& options = {});
        TimeHandle Every(float seconds, const std::function<void()>& function, const EveryOptions& options = {});
        TimeHandle Animate(const std::function<void(float)>& function, const AnimateOptions& options);

        template<typename Component, typename T>
        TimeHandle AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options) {
            return StartOwn(TaskKind::Motion, MotionCalls::AnimateValue, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return calls.AnimateValue(entity, field, to, options, script); });
        }

        template<std::derived_from<Widget> T, typename Base, typename Field>
        TimeHandle AnimateValue(T& widget, Field Base::* field, const AnimatedValue<Field>& to, const AnimateValueOptions<AnimatedValue<Field>>& options) {
            return StartOwn(TaskKind::Motion, MotionCalls::AnimateValue, [&](TimedCalls& calls, const Ref<ScriptOwner>& script) { return StartWidgetAnimation(calls, widget, field, to, options, script); });
        }

        TimeHandle MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options);
        TimeHandle MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options);
        TimeHandle Follow(const Entity& entity, const Entity& target, const FollowOptions& options);

        Sequence StartSequence(const SequenceOptions& options = {});

        Talk StartDialogue(const std::string& name);
        Talk StartDialogue(const std::string& name, const TalkOptions& options);
        Talk StartDialogue(const Ref<Dialogue>& dialogue);
        Talk StartDialogue(const Ref<Dialogue>& dialogue, const TalkOptions& options);

    protected:
        TaskOwner() = default;
        virtual ~TaskOwner() = default;

    private:
        virtual void RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start) = 0;

        TimeHandle StartOwn(TaskKind kind, const char* call, const std::function<TimeHandle(TimedCalls& calls, const Ref<ScriptOwner>& script)>& start);
    };
}
