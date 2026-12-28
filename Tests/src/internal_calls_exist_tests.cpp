#include <Thane.h>

#ifndef THN_ENGINE
    #error "This file looks at the engine from the inside, so it needs THN_ENGINE"
#endif

using namespace Thane;

#define INTERNAL_CALL(type, name, ...) \
    template<typename T> concept Has##type##name = requires(T& object) { __VA_ARGS__; }; \
    static_assert(Has##type##name<type>, #type "::" #name " isn't there with these arguments, so internal_calls_tests.cpp proves nothing about it");

namespace {
    #include "internal_calls.inc"
}
