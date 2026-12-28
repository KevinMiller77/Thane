#undef THN_ENGINE
#include <Thane.h>

using namespace Thane;

#define INTERNAL_CALL(type, name, ...) \
    template<typename T> concept Opens##type##name = requires(T& object) { __VA_ARGS__; }; \
    static_assert(!Opens##type##name<type>, "A game can call " #type "::" #name);

namespace {
    #include "internal_calls.inc"
}

void MakeWhatScrollsAsAGameDoes(Screen& screen) {
    screen.Add<List>();
    screen.Add<Scroll>();
}

TimeHandle AnimateAWidgetAsAGameDoes(Scene& scene, Widget& widget) {
    return scene.AnimateValue(widget, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
}
