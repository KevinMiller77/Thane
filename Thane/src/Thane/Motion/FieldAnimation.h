#pragma once

#include <cmath>
#include <concepts>
#include <memory>
#include <string>
#include <type_traits>

#include <Math/Math.h>
#include <Scene/Entity.h>
#include <Utils/TypeName.h>

#include "MotionCalls.h"
#include "TimedCalls.h"
#include "ValueAnimation.h"

namespace Thane {
    class FieldAnimations;

    template<typename T>
    concept WholeNumberVector = requires(const T& value) { requires std::is_integral_v<std::remove_cvref_t<decltype(value.X)>>; };

    template<typename T>
    concept ChangesInParts = !std::is_arithmetic_v<T> && !WholeNumberVector<T> && requires(const T& first, const T& second, float part) {
        { first + second } -> std::convertible_to<T>;
        { first - second } -> std::convertible_to<T>;
        { (first - second) * part } -> std::convertible_to<T>;
    };

    template<typename T>
    concept Animatable = std::is_same_v<T, int> || std::is_same_v<T, float> || ChangesInParts<T>;

    template<typename T>
    concept Turnable = std::is_same_v<T, float> || std::is_same_v<T, Vec2f> || std::is_same_v<T, Vec3f> || std::is_same_v<T, Vec4f>;

    template<Turnable T>
    T GetShortestTurn(T turn) {
        constexpr float fullTurn = 2.0f * MATH_PI;
        if constexpr (std::is_same_v<T, float>) {
            return std::remainder(turn, fullTurn);
        }
        else {
            for (int i = 0; i < (int)(sizeof(T) / sizeof(float)); i++)
                turn[i] = std::remainder(turn[i], fullTurn);

            return turn;
        }
    }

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

        static void ReportThatItCannotTurn();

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
            : ComponentAnimation(entity, timing, owner), m_Field(field), m_GivenFrom(options.From), m_TakesShortestTurn(options.ShortestTurn), m_From(to), m_To(to) {}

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
            m_From = m_GivenFrom.value_or(value);
            value = m_From;
        }

        void Show(float part) override {
            if (!CanShow())
                Stop();
            else
                GetEntity().template GetComponent<Component>().*m_Field = GetValue(part);
        }

    private:
        T GetValue(float part) const {
            if (part == 1.0f)
                return m_To;

            if constexpr (Turnable<T>) {
                if (m_TakesShortestTurn)
                    return m_From + GetShortestTurn(m_To - m_From) * part;
            }

            if constexpr (std::is_same_v<T, int>)
                return (int)std::lround(m_From + ((double)m_To - m_From) * part);
            else
                return m_From + (m_To - m_From) * part;
        }

        T Component::* m_Field;
        std::optional<T> m_GivenFrom;
        bool m_TakesShortestTurn;

        T m_From;
        T m_To;
    };

    template<typename Component, typename T>
    Ref<ComponentAnimation> MakeFieldAnimation(const Entity& entity, T Component::* field, const T& to, const AnimateValueOptions<T>& options, const Ref<ScriptOwner>& owner = nullptr) {
        static_assert(Animatable<T>, "AnimateValue needs an int, a float, a Vec2f, Vec3f or Vec4f, or a type with +, - and * float. For anything else there is Animate");

        if constexpr (Animatable<T>) {
            if (options.ShortestTurn && !Turnable<T>)
                ComponentAnimation::ReportThatItCannotTurn();

            if (const std::optional<AnimateOptions> timing = ValueAnimation::CheckOptions(options.GetTiming(), MotionCalls::AnimateValue))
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
