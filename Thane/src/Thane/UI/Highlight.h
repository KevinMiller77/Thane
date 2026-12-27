#pragma once

namespace Thane {
    class Widget;

    enum class HighlightedBy { Mouse, Keys, KeysUntilNextMenu };

    class Highlight {
    public:
        static void Use(HighlightedBy by);
        static bool IsByKeys();

        static void HearMouse();
        static void OpenNextMenu();

        static void MoveTo(Widget* widget);
        static Widget* Get();

        static void Reset();
    };
}
