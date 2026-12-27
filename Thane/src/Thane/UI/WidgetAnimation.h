#pragma once

#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <Motion/ValueWay.h>

#include "AnimatedField.h"
#include "Widget.h"

namespace Thane {
    class WidgetAnimation;

    struct AnimatedWidget {
        Widget* Here = nullptr;
        std::vector<WidgetAnimation*> Animations;
    };

    class WidgetAnimation : public ValueAnimation {
    public:
        static TimeHandle Start(const Ref<WidgetAnimation>& animation);

        WidgetAnimation(Widget& widget, const AnimateOptions& options, const Ref<ScriptOwner>& owner);

        bool CanStart() const override;
        bool IsGone() const override;
        std::string GetTarget() const override;

        void LetGoOfFunctions() override;

    protected:
        bool Begin() override;
        bool CanShow() const override { return !IsGone(); }

        virtual bool HasSameField(const WidgetAnimation& other) const = 0;
        virtual bool HasStart() const = 0;
        virtual void ShowStart() = 0;

    private:
        bool WarnsAboutNoStart() const;

        Ref<AnimatedWidget> m_Widget;
        std::string m_Name;
    };

    template<typename Owner, typename Field>
    class WidgetFieldAnimation : public WidgetAnimation {
    public:
        using T = AnimatedValue<Field>;

        WidgetFieldAnimation(Owner& widget, Field Owner::* field, const T& to, const AnimateValueOptions<T>& options, const AnimateOptions& timing, const Ref<ScriptOwner>& owner)
            : WidgetAnimation(widget, timing, owner), m_Owner(&widget), m_Field(field), m_Way(to, options) {}

        Ref<ValueAnimation> Copy() const override { return CreateRef<WidgetFieldAnimation>(*this); }

    protected:
        bool HasSameField(const WidgetAnimation& other) const override {
            const auto* same = dynamic_cast<const WidgetFieldAnimation*>(&other);
            return same && same->m_Field == m_Field;
        }

        bool HasStart() const override { return m_Way.HasGivenFrom() || FindValue(); }
        void ShowStart() override { m_Owner->*m_Field = m_Way.BeginAt(FindValue().value_or(T())); }

        void Show(float part) override {
            if (!CanShow())
                Stop();
            else
                m_Owner->*m_Field = m_Way.GetValue(part);
        }

    private:
        std::optional<T> FindValue() const {
            if constexpr (IsLive<Field>)
                return (m_Owner->*m_Field).Get();
            else
                return m_Owner->*m_Field;
        }

        Owner* m_Owner;
        Field Owner::* m_Field;
        ValueWay<T> m_Way;
    };

    template<typename Owner, typename Field>
    Ref<WidgetAnimation> MakeWidgetAnimation(Owner& widget, Field Owner::* field, const AnimatedValue<Field>& to, const AnimateValueOptions<AnimatedValue<Field>>& options, const Ref<ScriptOwner>& owner = nullptr) {
        const std::optional<AnimateOptions> timing = CheckAnimateValueOptions(options);
        if constexpr (Animatable<AnimatedValue<Field>>) {
            if (timing)
                return CreateRef<WidgetFieldAnimation<Owner, Field>>(widget, field, to, options, *timing, owner);
        }

        return nullptr;
    }

    template<std::derived_from<Widget> T, typename Base, typename Field>
    TimeHandle StartWidgetAnimation(T& widget, Field Base::* field, const AnimatedValue<Field>& to, const AnimateValueOptions<AnimatedValue<Field>>& options, const Ref<ScriptOwner>& owner) {
        const Ref<WidgetAnimation> animation = MakeWidgetAnimation<Base, Field>(widget, field, to, options, owner);
        return animation ? WidgetAnimation::Start(animation) : TimeHandle();
    }
}
