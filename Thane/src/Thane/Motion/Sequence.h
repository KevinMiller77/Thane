#pragma once

#include <functional>
#include <string>
#include <type_traits>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Events/Events.h>
#include <Math/Math.h>
#include <Scene/OwnedFunction.h>
#include <UI/AnimatedField.h>

#include "MoveOptions.h"
#include "SpeedChanges.h"
#include "TimeHandle.h"
#include "ValueAnimation.h"

namespace Thane {
    class Dialogue;
    class Entity;
    class EntityMove;
    class Path;
    class SequenceStep;
    class SequenceTask;
    class TogetherStep;
    struct TalkOptions;

    struct SequenceOptions {
        bool UsesAppTime = false;
    };

    class Sequence : public TimeHandle {
    public:
        Sequence() = default;

        Sequence& Do(const std::function<void()>& function);
        Sequence& Wait(float seconds);
        Sequence& Until(const std::function<bool()>& isTrue);

        template<typename Event>
        Sequence& UntilEvent() {
            return AddUntilEvent([](const std::function<void()>& onEvent) {
                return Events::Listen<Event>([onEvent](const Event&) { onEvent(); });
            });
        }

        template<typename Component, typename T>
        Sequence& AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options);
        template<std::derived_from<Widget> T, typename Base, typename Field>
        Sequence& AnimateValue(T& widget, Field Base::* field, const AnimatedValue<Field>& to, const AnimateValueOptions<AnimatedValue<Field>>& options);
        Sequence& Animate(const std::function<void(float)>& function, const AnimateOptions& options);
        Sequence& MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options);
        Sequence& MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options);
        Sequence& ChangeSpeed(float speed, const SpeedOptions& options = {});

        Sequence& Talk(const std::string& name);
        Sequence& Talk(const std::string& name, const TalkOptions& options);
        Sequence& Talk(const Ref<Dialogue>& dialogue);
        Sequence& Talk(const Ref<Dialogue>& dialogue, const TalkOptions& options);

        Sequence& Together(const std::function<void(Sequence&)>& addSteps);
        Sequence& Repeat(int times);

        int GetStep() const;

    THANE_INTERNAL:
        explicit Sequence(const Ref<SequenceTask>& task);

    private:
        using ListenTo = std::function<Listener(const std::function<void()>&)>;

        Sequence& AddUntilEvent(const ListenTo& listen);
        Sequence& AddAnimation(const char* step, bool usesAppTime, const std::function<Ref<ValueAnimation>()>& make);
        Sequence& AddMove(const char* step, const std::function<Ref<EntityMove>()>& make);

        bool CanAdd(const char* step) const;
        static void ReportAppTime(const char* step, bool usesAppTime);
        void AddStep(const Ref<SequenceStep>& step);
        bool IsGivenByItsScript() const;
        bool IsGivenByUnreadyScript() const;
        void RunAsOwner(const std::function<void()>& run) const;

        template<typename Signature>
        OwnedFunction<Signature> Own(const std::function<Signature>& function, const char* step) const;

        Ref<SequenceTask> m_Sequence;
        Ref<TogetherStep> m_Group;
    };
}
