#pragma once

#include <string>

#include <Core/ThaneInternal.h>

namespace Thane {
    class Autopilot {
    public:
        static void Init();

    THANE_INTERNAL:
        static bool PlayAtOnce(const std::string& line);
    };
}
