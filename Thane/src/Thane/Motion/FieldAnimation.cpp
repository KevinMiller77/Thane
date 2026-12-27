#include "FieldAnimation.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Scene/Components.h>
#include <Utils/Logging.h>

#include "EntityMoves.h"
#include "FieldAnimations.h"

namespace Thane {
    LogStr( The,      "the " );
    LogStr( Of,       " of " );
    LogStr( NoEntity, "an entity that isn't there" );

    ComponentAnimation::ComponentAnimation(const Entity& entity, const AnimateOptions& options, const Ref<ScriptOwner>& owner)
        : ValueAnimation(options, owner), m_Entity(entity) {
        if (entity.IsValid())
            m_FieldAnimations = entity.GetScene()->GetFieldAnimations();
    }

    bool ComponentAnimation::CanStart() const {
        if (!m_Entity.IsValid()) {
            LOG_ERR("[Motion] AnimateValue is given an entity that isn't there, so nothing is started\n");
            return false;
        }

        if (!HasComponent()) {
            LOG_ERR("[Motion] %s has no %s that AnimateValue could change, so nothing is started. For a field from a base, cast it to one of the component: static_cast<float Component::*>( &Component::Field )\n", m_Entity.GetName().c_str(), GetComponentName().c_str());
            return false;
        }

        return !RefusesToMoveMover();
    }

    bool ComponentAnimation::RefusesToMoveMover() const {
        if (!ChangesTranslation() || !m_Entity.HasComponent<MoverComponent2D>())
            return false;

        LOG_ERR("[Motion] %s has a mover, and AnimateValue would take it through walls, so it isn't moved. Set the Velocity of its MoverComponent2D\n", m_Entity.GetName().c_str());
        return true;
    }

    bool ComponentAnimation::IsGone() const {
        return m_FieldAnimations.expired() || !HasComponent();
    }

    std::string ComponentAnimation::GetTarget() const {
        return LogStr::The + GetComponentName() + LogStr::Of + (m_Entity.IsValid() ? m_Entity.GetName() : LogStr::NoEntity);
    }

    // Asked again on the way, because what it needs can go and a mover can be added
    bool ComponentAnimation::CanShow() const {
        return !IsGone() && !RefusesToMoveMover();
    }

    // After the delay, so until then another animation of the same field goes on
    bool ComponentAnimation::Begin() {
        const Ref<FieldAnimations> animations = m_FieldAnimations.lock();
        if (!animations || !CanShow())
            return false;

        animations->TakeOver(*this);
        if (ChangesTranslation())
            m_Entity.GetScene()->GetEntityMoves().Stop(m_Entity);

        ShowStart();

        return true;
    }

    void ComponentAnimation::LetGoOfFunctions() {
        ValueAnimation::LetGoOfFunctions();
        if (const Ref<FieldAnimations> animations = m_FieldAnimations.lock())
            animations->Remove(*this);
    }

    // One field has one animation. The old one ends without OnDone, and the new one goes on from where the value is
    void FieldAnimations::TakeOver(ComponentAnimation& next) {
        std::vector<ComponentAnimation*>& animations = m_ByEntity[next.GetEntity().GetID()];
        for (ComponentAnimation* animation : animations) {
            if (animation->HasSameField(next))
                animation->Stop();
        }

        animations.push_back(&next);
    }

    // Something else moves it now
    void FieldAnimations::StopMoving(const Entity& entity) {
        const auto found = m_ByEntity.find(entity.GetID());
        if (found == m_ByEntity.end())
            return;

        for (ComponentAnimation* animation : found->second) {
            if (animation->ChangesTranslation())
                animation->Stop();
        }
    }

    void FieldAnimations::Remove(ComponentAnimation& animation) {
        const auto found = m_ByEntity.find(animation.GetEntity().GetID());
        if (found == m_ByEntity.end())
            return;

        std::erase(found->second, &animation);
        if (found->second.empty())
            m_ByEntity.erase(found);
    }

    bool FieldAnimations::IsTranslating(const Entity& entity) const {
        const auto found = m_ByEntity.find(entity.GetID());
        return found != m_ByEntity.end() && std::any_of(found->second.begin(), found->second.end(), [](const ComponentAnimation* animation) { return animation->ChangesTranslation() && animation->IsRunning(); });
    }

    // Also when the animation is one of a parent, because then it is taken along
    bool FieldAnimations::IsMoving(const Entity& entity) const {
        for (Entity moved = entity; moved; moved = moved.GetParent()) {
            const auto found = m_ByEntity.find(moved.GetID());
            if (found != m_ByEntity.end() && std::any_of(found->second.begin(), found->second.end(), [](const ComponentAnimation* animation) { return animation->ChangesTransform() && animation->IsRunning(); }))
                return true;
        }

        return false;
    }
}
