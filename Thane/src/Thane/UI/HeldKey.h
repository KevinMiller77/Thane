#pragma once

#include <optional>

#include "Side.h"

namespace Thane {
    struct ActionEvent;
    class Widget;

    enum class KeyUse { NothingYet, GoesThatWay, Changes, Presses, NothingMore };

    class HeldKey {
    public:
        static std::optional<Side> FindStep(const ActionEvent& move, std::optional<float> repeatDelay);
        static KeyUse GetUse();
        static bool Presses(const Widget& widget);

        static void UseFor(KeyUse use, Widget* widget = nullptr);
        static void EndUse();
        static void EndUnlessFor(const Widget* focused);

        static void LetGoOfSide();
        static void LetGoOfPress();
        static void LetGo();
    };
}
