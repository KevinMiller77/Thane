#pragma once

namespace Thane {
    class AppState;

    class ScreenKeys {
    public:
        static void Refresh();
        static void Forget(const AppState* state);
        static void Reset();
    };
}
