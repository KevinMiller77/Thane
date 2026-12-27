#pragma once

#include <memory>
#include <string>
#include <type_traits>

#include <Scene/Entity.h>
#include <Utils/TypeName.h>

#include "MotionCalls.h"
#include "TimedCalls.h"
#include "ValueWay.h"

namespace Thane {
    class FieldAnimations;

    class ComponentAnimation : public ValueAnimation {
    public:
        ComponentAnimation(const Entity& entity, const AnimateOptions& options, const Ref<ScriptOwner>& owner);

        const Entity& GetEntity() const { return m_Entity; }
        Entity GetMoved() const override { return ChangesTransform() && !IsGone() ? m_Entity : Entity(); }

        bool CanStart() const override;
        bool IsGone() const override;
        std::string GetTarget() const override;

        virtual bool HasSameField(const ComponentAnimation& other) const = 0;
        virtual bool ChangesTransform() const = 0;
        virtual bool ChangesTranslation() const = 0;

        void LetGoOfFunctions() override;

    protected:
        bool Begin() override;

        bool CanShow() const override;
        virtual bool HasComponent() const = 0;
        virtual std::string GetComponentName() const = 0;
        virtual void ShowStart() = 0;

    private:
        bool RefusesToMoveMover() const;

        Entity m_Entity;
        std::weak_ptr<FieldAnimations> m_FieldAnimations;
    };

    template<typename Component, Animatable T>
    class FieldAnimation : public ComponentAnimation {
    public:
        FieldAnimation(const Entity& entity, T Component::* field, const T& to, const AnimateValueOptions<T>& options, const AnimateOptions& timing, const Ref<ScriptOwner>& owner)
            : ComponentAnimation(entity, timing, owner), m_Field(field), m_Way(to, options) {}

        Ref<ValueAnimation> Copy() const override { return CreateRef<FieldAnimation>(*this); }

        bool HasSameField(const ComponentAnimation& other) const override {
            const auto* same = dynamic_cast<const FieldAnimation*>(&other);
            return same && same->m_Field == m_Field;
        }

        bool ChangesTransform() const override { return std::is_same_v<Component, TransformComponent>; }

        bool ChangesTranslation() const override {
            if constexpr (std::is_same_v<Component, TransformComponent> && std::is_same_v<T, Vec3f>)
                return m_Field == &Component::Translation;
            else
                return false;
        }

    protected:
        bool HasComponent() const override { return GetEntity().template HasComponent<Component>(); }
        std::string GetComponentName() const override { return std::string(FindLastName(GetCompilerTypeName<Component>())); }

        void ShowStart() override {
            T& value = GetEntity().template GetComponent<Component>().*m_Field;
            value = m_Way.BeginAt(value);
        }

        void Show(float part) override {
            if (!CanShow())
                Stop();
            else
                GetEntity().template GetComponent<Component>().*m_Field = m_Way.GetValue(part);
        }

    private:
        T Component::* m_Field;
        ValueWay<T> m_Way;
    };

    template<typename Component, typename T>
    Ref<ComponentAnimation> MakeFieldAnimation(const Entity& entity, T Component::* field, const T& to, const AnimateValueOptions<T>& options, const Ref<ScriptOwner>& owner = nullptr) {
        const std::optional<AnimateOptions> timing = CheckAnimateValueOptions(options);
        if constexpr (Animatable<T>) {
            if (timing)
                return CreateRef<FieldAnimation<Component, T>>(entity, field, to, options, *timing, owner);
        }

        return nullptr;
    }

    template<typename Component, typename T>
    TimeHandle TimedCalls::AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options, const Ref<ScriptOwner>& owner) {
        const Ref<ComponentAnimation> animation = MakeFieldAnimation(entity, field, to, options, owner);
        return animation ? Start(animation) : TimeHandle();
    }

    template<typename Component, typename T>
    Sequence& Sequence::AnimateValue(const Entity& entity, T Component::* field, const std::type_identity_t<T>& to, const AnimateValueOptions<std::type_identity_t<T>>& options) {
        return AddAnimation(MotionCalls::AnimateValue, options.UsesAppTime, [&] { return MakeFieldAnimation(entity, field, to, options); });
    }
}
