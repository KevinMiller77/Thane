#include "AnimInstance.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>
#include <utility>

#include <Debugging/Instrumentor.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    AnimInstance::AnimInstance(const AssetRef<AnimStateMachine>& stateMachine)
        : m_StateMachine(stateMachine) {
        if (m_StateMachine.Get() && m_StateMachine.Get()->GetStateCount() > 0)
            EnterState(m_StateMachine.Get()->GetEntryState(), false);
    }

    void AnimInstance::SetFloat(const std::string& name, float value) {
        const bool isNew = m_Floats.insert_or_assign(name, value).second;
        if (isNew)
            WarnIfNobodyAsksFor(name, AnimCondition::Kind::Float);
    }

    void AnimInstance::SetBool(const std::string& name, bool value) {
        const bool isNew = m_Bools.insert_or_assign(name, value).second;
        if (isNew)
            WarnIfNobodyAsksFor(name, AnimCondition::Kind::Bool);
    }

    void AnimInstance::SetTrigger(const std::string& name) {
        WarnIfNobodyAsksFor(name, AnimCondition::Kind::Trigger);

        if (CanLeaveStateBy(name))
            m_Triggers.insert(name);
    }

    bool AnimInstance::CanLeaveStateBy(const std::string& trigger) const {
        if (!m_StateMachine.Get())
            return false;

        const std::vector<AnimTransition>& transitions = m_StateMachine.Get()->GetTransitions();
        return std::any_of(transitions.begin(), transitions.end(), [&](const AnimTransition& transition) {
            const auto isTrigger = [&](const AnimCondition& condition) { return condition.Type == AnimCondition::Kind::Trigger && condition.Param == trigger; };
            return LeadsFromHere(transition) && std::any_of(transition.Conditions.begin(), transition.Conditions.end(), isTrigger);
        });
    }

    // Once for each name in each state machine
    void AnimInstance::WarnIfNobodyAsksFor(const std::string& name, AnimCondition::Kind kind) const {
        if (!m_StateMachine.Get())
            return;

        std::vector<std::string> known;
        for (const AnimTransition& transition : m_StateMachine.Get()->GetTransitions()) {
            for (const AnimCondition& condition : transition.Conditions) {
                if (condition.Type == kind)
                    known.push_back(condition.Param);
            }
        }

        static std::set<std::tuple<std::string, std::string, AnimCondition::Kind>> s_Reported;
        const bool isKnown = std::find(known.begin(), known.end(), name) != known.end();
        const std::string machine = m_StateMachine.Get()->GetCodeNameOrID();
        if (!isKnown && s_Reported.insert({ machine, name, kind }).second)
            LOG_WRN("[AnimInstance] No transition of %s asks for a %s named %s%s\n", machine.c_str(), GetEnumNames<AnimCondition::Kind>().at(kind).c_str(), name.c_str(), SuggestClosest(name, known).c_str());
    }

    float AnimInstance::GetFloat(const std::string& name) const {
        auto it = m_Floats.find(name);

        return it == m_Floats.end() ? 0.0f : it->second;
    }

    bool AnimInstance::GetBool(const std::string& name) const {
        auto it = m_Bools.find(name);

        return it != m_Bools.end() && it->second;
    }

    void AnimInstance::SetFacing(const Vec2f& direction) {
        if (direction.X == 0.0f && direction.Y == 0.0f)
            return;

        m_FacingAngle = Direction::FromVector(direction);
    }

    void AnimInstance::JumpToState(const std::string& name) {
        const Ref<AnimStateMachine>& machine = m_StateMachine.Get();
        uint32_t state = machine ? machine->FindState(name) : AnimStateMachine::NoState;
        if (state == AnimStateMachine::NoState) {
            LOG_ERR("[AnimInstance] No state named %s%s\n", name.c_str(), machine ? machine->SuggestState(name).c_str() : "");
            return;
        }

        EnterState(state, IsOverridePlaying());
    }

    void AnimInstance::PlayOverride(const Ref<AnimSequence>& sequence, float playRate) {
        m_Override = sequence;
        m_OverrideRate = playRate;
        m_OverrideTime = 0.0f;

        if (m_Override) {
            WarnAboutNotifies(*m_Override);
            CollectNotifies(*m_Override, -1.0f, 0.0f, false);
        }
    }

    // What was triggered in the state before is over with it
    void AnimInstance::EnterState(uint32_t state, bool isCovered) {
        m_State = state;
        m_StateTime = 0.0f;
        m_Triggers.clear();

        const AnimSequence* sequence = GetActiveSequence();
        if (sequence && !isCovered) {
            WarnAboutNotifies(*sequence);
            CollectNotifies(*sequence, -1.0f, 0.0f, sequence->IsLooping());
        }
    }

    // Once for each notify. The directions can have different lengths, so the others are only looked at when this one is too short
    void AnimInstance::WarnAboutNotifies(const AnimSequence& sequence) const {
        const Ref<Flipbook>& book = sequence.GetFlipbook(m_FacingAngle);
        if (!book)
            return;

        for (const AnimNotify& notify : sequence.GetNotifies()) {
            if (notify.Frame < book->GetFrameCount() || notify.Frame < sequence.GetFrameCount())
                continue;

            static std::set<std::tuple<std::string, std::string, uint32_t>> s_Reported;
            const std::string owner = sequence.GetCodeNameOrID();
            if (s_Reported.insert({ owner, notify.Name, notify.Frame }).second)
                LOG_WRN("[AnimInstance] %s has the notify %s at frame %u, but only %u frames, counted from 0. It never comes\n", owner.c_str(), notify.Name.c_str(), notify.Frame, sequence.GetFrameCount());
        }
    }

    bool AnimInstance::ConditionHolds(const AnimCondition& condition) const {
        switch (condition.Type) {
            case AnimCondition::Kind::Bool:
                return GetBool(condition.Param) == condition.BoolValue;
            case AnimCondition::Kind::Trigger:
                return m_Triggers.count(condition.Param) > 0;
            case AnimCondition::Kind::SequenceEnded: {
                const AnimSequence* sequence = m_StateMachine.Get()->GetState(m_State).Sequence.get();
                return !sequence || sequence->HasEndedAt(m_StateTime, m_FacingAngle);
            }
            case AnimCondition::Kind::Float:
                return IsComparisonTrue(GetFloat(condition.Param), condition.Op, condition.Value);
        }

        return false;
    }

    bool AnimInstance::LeadsFromHere(const AnimTransition& transition) const {
        if (transition.To == AnimStateMachine::NoState)
            return false;

        return transition.From == m_State || (transition.From == AnimStateMachine::AnyState && transition.To != m_State);
    }

    const AnimTransition* AnimInstance::FindTransition() const {
        for (const AnimTransition& transition : m_StateMachine.Get()->GetTransitions()) {
            if (!LeadsFromHere(transition))
                continue;

            bool allHold = true;
            for (const AnimCondition& condition : transition.Conditions)
                allHold = allHold && ConditionHolds(condition);

            if (allHold)
                return &transition;
        }

        return nullptr;
    }

    // Those that came up after the previous time. All from the first one if that is negative.
    std::vector<uint32_t> AnimInstance::FindPassedFrames(const AnimSequence& sequence, float previousTime, float time, bool loops) const {
        const Ref<Flipbook>& book = sequence.GetFlipbook(m_FacingAngle);
        if (!book || book->GetFrameCount() == 0)
            return {};

        int64_t firstTick = previousTime < 0.0f ? 0 : sequence.GetTickAt(previousTime) + 1;
        int64_t lastTick = sequence.GetTickAt(time);

        int64_t ticksPerLoop = book->GetTickCount();
        if (!loops)
            lastTick = std::min(lastTick, ticksPerLoop - 1);
        else if (lastTick - firstTick >= ticksPerLoop)
            firstTick = lastTick - ticksPerLoop + 1;

        std::vector<uint32_t> passed;
        int64_t previousFrame = firstTick == 0 ? -1 : (int64_t)book->GetFrameIndexAt(firstTick - 1, loops);
        for (int64_t tick = firstTick; tick <= lastTick; tick++) {
            uint32_t frame = book->GetFrameIndexAt(tick, loops);
            if ((int64_t)frame != previousFrame)
                passed.push_back(frame);

            previousFrame = frame;
        }

        return passed;
    }

    void AnimInstance::CollectNotifies(const AnimSequence& sequence, float previousTime, float time, bool loops) {
        if (sequence.GetNotifies().empty())
            return;

        for (uint32_t frame : FindPassedFrames(sequence, previousTime, time, loops)) {
            for (const AnimNotify& notify : sequence.GetNotifies()) {
                if (notify.Frame == frame)
                    m_ReachedNotifies.push_back(notify.Name);
            }
        }
    }

    void AnimInstance::CollectPictures(const AnimSequence& sequence, float previousTime, float time, bool loops) {
        bool flipX = false;
        const Ref<Flipbook>& book = sequence.GetFlipbook(m_FacingAngle, &flipX);

        for (uint32_t frame : FindPassedFrames(sequence, previousTime, time, loops)) {
            if (book->HasShapes(frame))
                CollectPicture({ book->GetSprite(frame), flipX });
        }
    }

    void AnimInstance::CollectPictureAt(const AnimSequence& sequence, float time, bool loops) {
        bool flipX = false;
        const Ref<Flipbook>& book = sequence.GetFlipbook(m_FacingAngle, &flipX);
        if (!book || book->GetFrameCount() == 0)
            return;

        uint32_t frame = book->GetFrameIndexAt(sequence.GetTickAt(time), loops);
        if (book->HasShapes(frame))
            CollectPicture({ book->GetSprite(frame), flipX });
    }

    void AnimInstance::CollectPicture(const FlippedPicture& picture) {
        if (std::find(m_PassedPictures.begin(), m_PassedPictures.end(), picture) == m_PassedPictures.end())
            m_PassedPictures.push_back(picture);
    }

    float AnimInstance::UpdateOverrideAndGetCoveredPart(float ts) {
        if (!m_Override)
            return 0.0f;

        float previous = m_OverrideTime;
        m_OverrideTime += ts * PlayRate * m_OverrideRate;
        CollectNotifies(*m_Override, previous, m_OverrideTime, false);
        CollectPictures(*m_Override, previous, m_OverrideTime, false);

        if (!m_Override->HasEndedAt(m_OverrideTime, m_FacingAngle))
            return 1.0f;

        float left = m_Override->GetLength(m_FacingAngle) - previous;
        m_Override = nullptr;

        return left > 0.0f ? std::min(left / (m_OverrideTime - previous), 1.0f) : 0.0f;
    }

    void AnimInstance::Update(float ts) {
        THN_PROFILE_FUNCTION();
        if (!m_StateMachine.Get() || m_State == AnimStateMachine::NoState)
            return;

        // What scripts have set since the last update
        const AnimTransition* transition = FindTransition();

        bool isLeftUnseen = transition && !m_Override;
        if (!isLeftUnseen)
            CollectShownPicture();

        float covered = UpdateOverrideAndGetCoveredPart(ts);

        if (transition)
            EnterState(transition->To, covered > 0.0f);

        const AnimState& state = m_StateMachine.Get()->GetState(m_State);
        const AnimSequence* sequence = state.Sequence.get();

        float previous = m_StateTime;
        m_StateTime += ts * PlayRate * state.PlayRate;
        float seenFrom = previous + (m_StateTime - previous) * covered;

        // At its end, before the sequence can start over
        bool endsNow = sequence && !sequence->HasEndedAt(previous, m_FacingAngle) && sequence->HasEndedAt(m_StateTime, m_FacingAngle);
        const AnimTransition* next = endsNow ? FindTransition() : nullptr;

        bool endsUnseen = next && (m_Override || sequence->HasEndedAt(seenFrom, m_FacingAngle));
        if (sequence && !m_Override && !endsUnseen) {
            bool loops = sequence->IsLooping() && !next;
            if (transition || covered > 0.0f)
                CollectPictureAt(*sequence, seenFrom, loops);

            CollectPictures(*sequence, seenFrom, m_StateTime, loops);
            CollectNotifies(*sequence, seenFrom, m_StateTime, loops);
        }
        m_CollectedPicture = { GetSprite(), IsFlippedX() };

        if (next) {
            EnterState(next->To, endsUnseen);
            if (!m_Override)
                m_CollectedPicture = {};
        }
    }

    std::vector<std::string> AnimInstance::TakeReachedNotifies() {
        return std::exchange(m_ReachedNotifies, {});
    }

    void AnimInstance::CollectShownPicture() {
        FlippedPicture shown { GetSprite(), IsFlippedX() };
        if (shown == m_CollectedPicture)
            return;

        if (shown.Picture && !shown.Picture->GetColliders().empty())
            CollectPicture(shown);
        m_CollectedPicture = shown;
    }

    // Those with shapes that were shown or skipped since the last call, the earliest first, without the one shown now
    std::vector<FlippedPicture> AnimInstance::TakePassedPictures() {
        m_CollectedPicture = { GetSprite(), IsFlippedX() };

        std::vector<FlippedPicture> passed = std::exchange(m_PassedPictures, {});
        if (!passed.empty() && passed.back() == m_CollectedPicture)
            passed.pop_back();

        return passed;
    }

    const AnimSequence* AnimInstance::GetActiveSequence() const {
        if (m_Override)
            return m_Override.get();

        if (m_State == AnimStateMachine::NoState)
            return nullptr;

        return m_StateMachine.Get()->GetState(m_State).Sequence.get();
    }

    const Flipbook* AnimInstance::GetActiveFlipbook(uint32_t& frame) const {
        const AnimSequence* sequence = GetActiveSequence();
        if (!sequence)
            return nullptr;

        const Ref<Flipbook>& book = sequence->GetFlipbook(m_FacingAngle);
        if (!book || book->GetFrameCount() == 0)
            return nullptr;

        float time = m_Override ? m_OverrideTime : m_StateTime;
        frame = book->GetFrameIndexAt(sequence->GetTickAt(time), sequence->IsLooping() && !m_Override);

        return book.get();
    }

    Ref<Sprite> AnimInstance::GetSprite() const {
        uint32_t frame = 0;
        const Flipbook* book = GetActiveFlipbook(frame);

        return book ? book->GetSprite(frame) : nullptr;
    }

    Ref<Texture2D> AnimInstance::GetTexture() const {
        uint32_t frame = 0;
        const Flipbook* book = GetActiveFlipbook(frame);

        return book ? book->GetTexture(frame) : nullptr;
    }

    bool AnimInstance::IsFlippedX() const {
        const AnimSequence* sequence = GetActiveSequence();
        if (!sequence)
            return false;

        bool flipX = false;
        sequence->GetFlipbook(m_FacingAngle, &flipX);

        return flipX;
    }

    const std::string& AnimInstance::GetStateName() const {
        static const std::string s_None;
        if (m_State == AnimStateMachine::NoState)
            return s_None;

        return m_StateMachine.Get()->GetState(m_State).Name;
    }
}
