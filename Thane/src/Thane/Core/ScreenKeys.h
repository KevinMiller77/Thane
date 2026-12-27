#pragma once

namespace Thane {
    class AppState;
    class Screen;

    class ScreenKeys {
    public:
        static Screen* GetScreen();
        static void SetScreen(Screen* screen);

        static void Scroll(float seconds);
        static void Refresh();
        static void WarnWithoutWayOut(float seconds);
        static void Forget(const AppState* state);
        static void Reset();
    };
}
