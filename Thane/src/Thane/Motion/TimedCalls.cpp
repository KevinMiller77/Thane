#include "TimedCalls.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <tuple>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "EntityMoves.h"
#include "FieldAnimation.h"
#include "FollowMove.h"
#include "PathMove.h"
#include "SequenceTask.h"
#include "StraightMove.h"

namespace Thane {
    Str( After   );
    Str( Every   );
    Str( Animate );

    namespace {
        struct DueTask {
            double PartOfFrame;
            size_t Order;

            Ref<ListedTask> Task;
            float FrameSeconds;

            bool operator>(const DueTask& other) const { return std::tie(PartOfFrame, Order) > std::tie(other.PartOfFrame, other.Order); }
        };
    }

    TimedCall::TimedCall(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner)
        : ListedTask(options.UsesAppTime, owner), m_Seconds(seconds), m_Function(function), m_SecondsLeft(options.StartsAtOnce ? 0.0f : seconds), m_TimesLeft(options.Times) {}

    // Until the next time it calls. How often it still does isn't in it
    float TimedCall::GetProgress() const {
        return m_Seconds > 0.0f ? 1.0f - GetSecondsLeft() / m_Seconds : 1.0f;
    }

    float TimedCall::GetSecondsLeft() const {
        return std::max((float)m_SecondsLeft, 0.0f);
    }

    // When in this frame it is due, from 0 to 1. Scenes and the app have frames of different lengths, and this fits both
    double TimedCall::GetPartOfFrame(float frameSeconds) const {
        return frameSeconds > 0.0f ? 1.0 + m_SecondsLeft / frameSeconds : 0.0;
    }

    // Otherwise a long one would look as if it runs until its time is over. Calling the function says who is gone
    void TimedCall::EndIfFunctionIsGone() {
        if (!IsRunning() || m_Function)
            return;

        m_Function();
        Stop();
    }

    void TimedCall::CallOnce() {
        if (m_TimesLeft != Forever)
            m_TimesLeft--;

        m_Function();
    }

    // The next one counts from when this one should have been, so it never drifts
    void TimedCall::RunWhenDue() {
        if (m_TimesLeft == 1) {
            Finish();
            return;
        }

        m_SecondsLeft += m_Seconds;
        CallOnce();
        if (!m_Function)
            Stop();
    }

    // All that is left is called now, as if the time had passed. One without an end just ends
    void TimedCall::RunToEnd() {
        if (m_TimesLeft != Forever) {
            m_SecondsLeft = 0.0;
            while (m_TimesLeft > 0 && IsRunning())
                CallOnce();
        }

        LetGoOfFunctions();
    }

    template<typename Signature>
    static bool CanCall(const OwnedFunction<Signature>& function, const char* name) {
        if (function)
            return true;

        LOG_ERR("[Motion] The function of %s can't be called, so nothing is started. Either there is none, or the script that gave it is gone\n", name);
        return false;
    }

    TimedCalls::~TimedCalls() {
        StopAll();
    }

    TimeHandle TimedCalls::After(float seconds, const OwnedFunction<void()>& function, const AfterOptions& options, const Ref<ScriptOwner>& owner) {
        if (!CanCall(function, Str::After))
            return {};

        if (!std::isfinite(seconds)) {
            LOG_ERR("[Motion] After is given %.2f seconds, so it is never called\n", seconds);
            return {};
        }

        if (seconds < 0.0f)
            LOG_ERR("[Motion] After is given %.2f seconds. A time can't be negative, so it is taken as 0\n", seconds);

        const EveryOptions once { .Times = 1, .UsesAppTime = options.UsesAppTime };
        return Add(CreateRef<TimedCall>(std::max(seconds, 0.0f), function, once, owner));
    }

    TimeHandle TimedCalls::Every(float seconds, const OwnedFunction<void()>& function, const EveryOptions& options, const Ref<ScriptOwner>& owner) {
        if (!CanCall(function, Str::Every))
            return {};

        if (!std::isfinite(seconds) || seconds < ListedTask::ShortestSeconds) {
            LOG_ERR("[Motion] Every is given %g seconds, so it never calls. It needs at least %g. For each frame there is OnUpdate\n", seconds, ListedTask::ShortestSeconds);
            return {};
        }

        if (options.Times < 1) {
            LOG_ERR("[Motion] Times of an Every is %d, so it never calls. It has to be 1 or more, and without an end leave it out\n", options.Times);
            return {};
        }

        return Add(CreateRef<TimedCall>(seconds, function, options, owner));
    }

    TimeHandle TimedCalls::Animate(const OwnedFunction<void(float)>& function, const AnimateOptions& options, const Ref<ScriptOwner>& owner) {
        if (!CanCall(function, Str::Animate))
            return {};

        const std::optional<AnimateOptions> checked = ValueAnimation::CheckOptions(options, Str::Animate);
        return checked ? Add(CreateRef<AnimatedFunction>(function, *checked, owner)) : TimeHandle();
    }

    // Without a delay it begins at once, so what is drawn this frame already has its first value
    TimeHandle TimedCalls::Start(const Ref<ComponentAnimation>& animation) {
        if (!animation->CanStart())
            return {};

        animation->BeginWithoutDelay();
        return Add(animation);
    }

    // The scene of the entity moves it at each step. It is in this list too, so that it ends with who started it
    TimeHandle TimedCalls::Start(const Ref<EntityMove>& move) {
        if (!move || !move->CanStart())
            return {};

        move->GetEntity().GetScene()->GetEntityMoves().Add(move);
        return Add(move);
    }

    TimeHandle TimedCalls::MoveAlong(const Entity& entity, const Path& path, const MoveAlongOptions& options, const Ref<ScriptOwner>& owner) {
        return Start(PathMove::Create(entity, path, options, owner));
    }

    TimeHandle TimedCalls::MoveTo(const Entity& entity, const Vec3f& place, const MoveToOptions& options, const Ref<ScriptOwner>& owner) {
        return Start(StraightMove::Create(entity, place, options, owner));
    }

    TimeHandle TimedCalls::Follow(const Entity& entity, const Entity& target, const FollowOptions& options, const Ref<ScriptOwner>& owner) {
        return Start(FollowMove::Create(entity, target, options, owner));
    }

    Sequence TimedCalls::StartSequence(const SequenceOptions& options) {
        return StartSequence(options, {});
    }

    // It has no steps yet. They are added until the next update, which begins with the first
    Sequence TimedCalls::StartSequence(const SequenceOptions& options, const SequenceOwner& owner) {
        const Ref<SequenceTask> sequence = CreateRef<SequenceTask>(options, owner);
        Add(sequence);

        return Sequence(sequence);
    }

    TimeHandle TimedCalls::Add(const Ref<ListedTask>& task) {
        m_Tasks.push_back(task);
        return TimeHandle(task);
    }

    // A kept handle keeps the task. Its functions go here, with all that they have captured
    void TimedCalls::StopAll() {
        for (const Ref<ListedTask>& task : std::exchange(m_Tasks, {})) {
            task->Stop();
            task->LetGoOfFunctions();
        }
    }

    size_t TimedCalls::CountRunningTimers(const Ref<ScriptOwner>& owner) const {
        return std::count_if(m_Tasks.begin(), m_Tasks.end(), [&](const Ref<ListedTask>& task) { return task->IsTimer() && task->BelongsTo(owner) && task->IsRunning(); });
    }

    void TimedCalls::StartFrame() {
        for (const Ref<ListedTask>& task : m_Tasks) {
            if (task->IsRunning())
                task->StartFrame();
        }
    }

    // Out of the list first, because what a function has captured can start something when it goes
    void TimedCalls::RemoveEnded() {
        std::vector<Ref<ListedTask>> ended;
        std::erase_if(m_Tasks, [&](const Ref<ListedTask>& task) {
            task->EndIfFunctionIsGone();
            if (task->IsRunning())
                return false;

            ended.push_back(task);
            return true;
        });

        for (const Ref<ListedTask>& task : ended)
            task->LetGoOfFunctions();
    }

    // What the functions start isn't looked at before the next frame. What a new scene starts before its first update is, with no time gone
    void TimedCalls::Run(std::optional<float> seconds, float appSeconds) {
        RemoveEnded();

        std::priority_queue<DueTask, std::vector<DueTask>, std::greater<>> due;
        for (size_t i = 0; i < m_Tasks.size(); i++) {
            const Ref<ListedTask>& task = m_Tasks[i];
            const std::optional<float> frameSeconds = task->GetFrameSeconds(seconds, appSeconds);
            if (!frameSeconds || task->WaitsForNextFrame())
                continue;

            const float passed = task->HasStartedInThisFrame() ? 0.0f : *frameSeconds;
            task->AddTime(passed);
            if (task->IsDue())
                due.push({ task->GetPartOfFrame(passed), i, task, passed });
        }

        while (!due.empty()) {
            const DueTask next = due.top();
            due.pop();
            if (!next.Task->IsRunning())
                continue;

            next.Task->RunWhenDue();
            if (next.Task->IsRunning() && next.Task->IsDue())
                due.push({ next.Task->GetPartOfFrame(next.FrameSeconds), next.Order, next.Task, next.FrameSeconds });
        }

        RemoveEnded();
    }
}
