#pragma once

#include <Core/ThaneCommon.h>

namespace Thane {
    class AppFrame {
    public:
        AppFrame();
        ~AppFrame();

        AppFrame(const AppFrame&) = delete;
        AppFrame& operator=(const AppFrame&) = delete;

        static uint64 GetNumber();
    };
}
