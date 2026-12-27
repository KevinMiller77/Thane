#include "Sequence.h"

#include <algorithm>
#include <cmath>

#include <Asset/AssetManager.h>
#include <Dialogue/Dialogue.h>
#include <Scene/RunningScript.h>
#include <Utils/Logging.h>

#include "MotionCalls.h"
#include "PathMove.h"
#include "SequenceTask.h"
#include "StraightMove.h"
#include "TalkStep.h"

namespace Thane {
    Sequence::Sequence(const Ref<SequenceTask>& task)
        : TimeHandle(task), m_Sequence(task) {}

    // From 1, and 0 when it is over
    int Sequence::GetStep() const {
        return m_Sequence ? m_Sequence->GetStep() : 0;
    }

    // One that couldn't start is empty, and that was an error already
    bool Sequence::CanAdd(const char* step) const {
        if (m_Sequence && !m_Sequence->IsRunning())
            LOG_ERR("[Motion] %s is added to a sequence that is over, so it never comes. Start a new one\n", step);
        if (!m_Sequence || !m_Sequence->IsRunning())
            return false;

        const bool isTooLate = m_Group && m_Group->IsOver();
        if (isTooLate)
            LOG_ERR("[Motion] %s is added to a Together that is over, so it never comes. Add it to the sequence\n", step);

        return !isTooLate;
    }

    void Sequence::ReportAppTime(const char* step, bool usesAppTime) {
        if (usesAppTime)
            LOG_ERR("[Motion] %s in a sequence is given UsesAppTime, but a step has the time of its sequence. Give it to StartSequence\n", step);
    }

    void Sequence::AddStep(const Ref<SequenceStep>& step) {
        if (m_Group)
            m_Group->Add(step);
        else
            m_Sequence->Add(step);
    }

    // Also when somebody else has called it. That of a state has no script, and there all is taken as its own
    bool Sequence::IsGivenByItsScript() const {
        const std::optional<ScriptOwners>& ofSequence = m_Sequence->GetSequenceOwner().OfFunctions;
        return ofSequence && (ofSequence->GetAll().empty() || RunningScript::IsInnermostOneOf(*ofSequence));
    }

    // A script in its constructor or destructor owns nothing, so nobody would notice when it is gone
    bool Sequence::IsGivenByUnreadyScript() const {
        return !IsGivenByItsScript() && !RunningScript::FindUnreadyScript().empty();
    }

    // As with After, what the script of the sequence gives belongs to that script, whoever has called it. What another one adds belongs to both
    void Sequence::RunAsOwner(const std::function<void()>& run) const {
        const std::optional<ScriptOwners>& ofSequence = m_Sequence->GetSequenceOwner().OfFunctions;
        if (!ofSequence || IsGivenByUnreadyScript()) {
            run();
            return;
        }

        ScriptOwners owners = *ofSequence;
        if (!IsGivenByItsScript())
            owners.AddAll(RunningScript::GetOwners());

        const RunningScript asOwner(owners);
        run();
    }

    template<typename Signature>
    OwnedFunction<Signature> Sequence::Own(const std::function<Signature>& function, const char* step) const {
        if (IsGivenByUnreadyScript() && RunningScript::RefuseUnreadyScript())
            return {};

        OwnedFunction<Signature> owned;
        RunAsOwner([&] { owned = function; });
        if (!owned)
            LOG_ERR("[Motion] The function of %s can't be called, so the sequence goes on without this step. Either there is none, or the script that gave it is gone\n", step);

        return owned;
    }

    Sequence& Sequence::Do(const std::function<void()>& function) {
        if (!CanAdd(DoStep::Name))
            return *this;

        if (const OwnedFunction<void()> owned = Own(function, DoStep::Name))
            AddStep(CreateRef<DoStep>(owned));

        return *this;
    }

    Sequence& Sequence::Wait(float seconds) {
        if (!CanAdd(WaitStep::Name))
            return *this;

        if (!std::isfinite(seconds)) {
            LOG_ERR("[Motion] Wait is given %.2f seconds, so the sequence goes on without it\n", seconds);
            return *this;
        }

        if (seconds < 0.0f)
            LOG_ERR("[Motion] Wait is given %.2f seconds. A time can't be negative, so it is taken as 0\n", seconds);

        if (seconds > 0.0f)
            m_Sequence->NoteThatItNeedsTime(WaitStep::Name, m_Group != nullptr);
        AddStep(CreateRef<WaitStep>(std::max(seconds, 0.0f)));
        return *this;
    }

    Sequence& Sequence::Until(const std::function<bool()>& isTrue) {
        if (!CanAdd(UntilStep::Name))
            return *this;

        if (const OwnedFunction<bool()> owned = Own(isTrue, UntilStep::Name))
            AddStep(CreateRef<UntilStep>(owned));

        return *this;
    }

    Sequence& Sequence::AddUntilEvent(const ListenTo& listen) {
        if (CanAdd(UntilEventStep::Name))
            AddStep(CreateRef<UntilEventStep>(listen));

        return *this;
    }

    // Made here and not at its turn, because now it is known whose function OnDone is
    Sequence& Sequence::AddAnimation(const char* step, bool usesAppTime, const std::function<Ref<ValueAnimation>()>& make) {
        if (!CanAdd(step))
            return *this;

        ReportAppTime(step, usesAppTime);

        Ref<ValueAnimation> animation;
        RunAsOwner([&] { animation = make(); });
        if (!animation)
            return *this;

        if (animation->GetSecondsLeft() > 0.0f)
            m_Sequence->NoteThatItNeedsTime(step, m_Group != nullptr);
        AddStep(CreateRef<AnimationStep>(step, animation));

        return *this;
    }

    Sequence& Sequence::Animate(const std::function<void(float)>& function, const AnimateOptions& options) {
        if (!CanAdd(MotionCalls::Animate))
            return *this;

        const OwnedFunction<void(float)> owned = Own(function, MotionCalls::Animate);
        if (!owned)
            return *this;

        return AddAnimation(MotionCalls::Animate, options.UsesAppTime, [&]() -> Ref<ValueAnimation> {
            const std::optional<AnimateOptions> checked = ValueAnimation::CheckOptions(options, MotionCalls::Animate);
            return checked ? CreateRef<AnimatedFunction>(owned, *checked, nullptr) : nullptr;
        });
    }

    // Made here for the same reason, and because a mistake is told where it was made
    Sequence& Sequence::AddMove(const char* step, const std::function<Ref<EntityMove>()>& make) {
        if (!CanAdd(step))
            return *this;

        Ref<EntityMove> move;
        RunAsOwner([&] { move = make(); });
        if (move)
            AddStep(CreateRef<MoveStep>(move));

        return *this;
    }

    Sequence& Sequence::MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options) {
        return AddMove(MotionCalls::MoveAlong, [&] { return PathMove::Create(entity, path, options, m_Sequence->GetSequenceOwner().Script); });
    }

    Sequence& Sequence::MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options) {
        return AddMove(MotionCalls::MoveTo, [&] { return StraightMove::Create(entity, place, options, m_Sequence->GetSequenceOwner().Script); });
    }

    // Loaded now, so one that isn't there is told where it was given
    Sequence& Sequence::Talk(const std::string& name, const TalkOptions& options) {
        return Talk(AssetManager::Load<Dialogue>(name), options);
    }

    Sequence& Sequence::Talk(const std::string& name) {
        return Talk(name, TalkOptions());
    }

    Sequence& Sequence::Talk(const Ref<Dialogue>& dialogue) {
        return Talk(dialogue, TalkOptions());
    }

    Sequence& Sequence::Talk(const Ref<Dialogue>& dialogue, const TalkOptions& options) {
        if (!CanAdd(TalkStep::Name))
            return *this;

        if (!dialogue) {
            LOG_ERR("[Motion] Talk is given a dialogue that is null, so the sequence goes on without it\n");
            return *this;
        }

        const OwnedFunction<void()> onDone = options.OnDone ? Own(options.OnDone, TalkStep::Name) : nullptr;
        if (options.OnDone && !onDone)
            return *this;

        ReportAppTime(TalkStep::Name, options.UsesAppTime);
        TalkOptions ofSequence = options;
        ofSequence.OnDone = nullptr;
        ofSequence.UsesAppTime = m_Sequence->UsesAppTime();

        TalkOwner owner = m_Sequence->GetSequenceOwner().OfTalks;
        owner.OnAnswers = [sequence = std::weak_ptr<SequenceTask>(m_Sequence)] {
            if (const Ref<SequenceTask> running = sequence.lock())
                running->GoOnAtAnswers();
        };
        AddStep(CreateRef<TalkStep>(dialogue, owner, ofSequence, onDone));

        return *this;
    }

    // Called at once, and what it adds runs at the same time when its turn comes
    Sequence& Sequence::Together(const std::function<void(Sequence&)>& addSteps) {
        if (!CanAdd(TogetherStep::Name))
            return *this;

        if (!addSteps) {
            LOG_ERR("[Motion] Together is given no function that adds steps, so the sequence goes on without it\n");
            return *this;
        }

        Sequence group = *this;
        group.m_Group = CreateRef<TogetherStep>(*m_Sequence);
        addSteps(group);
        AddStep(group.m_Group);

        return *this;
    }

    Sequence& Sequence::Repeat(int times) {
        if (!CanAdd(RepeatStep::Name))
            return *this;

        if (m_Group) {
            LOG_ERR("[Motion] Repeat is given to the steps of a Together, so it is left out. It goes back to the first step of the whole sequence\n");
            return *this;
        }

        if (times < 1) {
            LOG_ERR("[Motion] Repeat is given %d times, so it is left out. It has to be 1 or more\n", times);
            return *this;
        }

        if (times > 1)
            m_Sequence->NoteThatItRepeats();
        AddStep(CreateRef<RepeatStep>(times));

        return *this;
    }

    Sequence& Sequence::ChangeSpeed(float speed, const SpeedOptions& options) {
        if (!CanAdd(ChangeSpeedStep::Name))
            return *this;

        const SequenceOwner& owner = m_Sequence->GetSequenceOwner();
        if (!owner.SceneSpeeds) {
            LOG_ERR("[Motion] ChangeSpeed is given to a sequence of a state or the app, which has no speed, so it is left out. Start the sequence in a scene, or call ChangeSpeed of the scene in a Do\n");
            return *this;
        }

        if (speed == 0.0f && !options.Seconds)
            m_Sequence->NoteThatTimeStops(m_Group != nullptr);
        AddStep(CreateRef<ChangeSpeedStep>(speed, options, *owner.SceneSpeeds, owner.Script));

        return *this;
    }
}
