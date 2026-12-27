#pragma once

namespace Thane {
    class AppState;

    class ScreenKeys {
    public:
        static void Refresh();
        static void WarnWithoutWayOut(float seconds);
        static void Forget(const AppState* state);
        static void Reset();
    };
}
