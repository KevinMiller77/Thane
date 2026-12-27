#include "AppFrame.h"

namespace Thane {
    static uint64 s_LastNumber = 0;
    static uint64 s_RunningNumber = 0;

    // Made once the time of a frame is measured. What starts from then on counts from the next one
    AppFrame::AppFrame() {
        s_RunningNumber = ++s_LastNumber;
    }

    AppFrame::~AppFrame() {
        s_RunningNumber = 0;
    }

    // 0 while no frame runs
    uint64 AppFrame::GetNumber() {
        return s_RunningNumber;
    }
}
