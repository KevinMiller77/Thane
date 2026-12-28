#pragma once

#include <string>

namespace Demo {
    // Set by FULL_SUITE_DEMO, such as "fast", "walk", "part:Moving" or "part:Moving,fast"
    struct ShowMode {
        std::string Part;
        bool IsFast = false;
        bool IsWalking = false;

        static ShowMode Read();
        void KeepForNextStart() const;
    };
}
