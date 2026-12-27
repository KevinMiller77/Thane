#pragma once

#include <concepts>
#include <type_traits>

#include <Core/Ref.h>
#include <Motion/TimeHandle.h>
#include <Motion/ValueAnimation.h>

#include "Live.h"

namespace Thane {
    class TimedCalls;
    class Widget;
    struct ScriptOwner;

    template<typename Field>
    struct WithoutLive : std::type_identity<Field> {};
    template<typename T>
    struct WithoutLive<Live<T>> : std::type_identity<T> {};

    template<typename Field>
    using AnimatedValue = GivenValue<typename WithoutLive<Field>::type>;

    template<std::derived_from<Widget> T, typename Base, typename Field>
    TimeHandle StartWidgetAnimation(TimedCalls& ofStarter, T& widget, Field Base::* field, const AnimatedValue<Field>& to, const AnimateValueOptions<AnimatedValue<Field>>& options, const Ref<ScriptOwner>& owner = nullptr);
}
