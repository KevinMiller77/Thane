#include "AppFrame.h"

namespace Thane {
    static uint64 s_LastNumber = 0;
    static uint64 s_RunningNumber = 0;

    // Made once the time of a frame is measured. What starts from then on counts from the next one
    AppFrame::AppFrame() {
        s_RunningNumber = ++s_LastNumber;
    }

    // The window measures a frame once all of it is over. What starts after this has seen none of the next one either
    void AppFrame::StartNext() const {
        s_RunningNumber = s_LastNumber + 1;
    }

    AppFrame::~AppFrame() {
        s_RunningNumber = 0;
    }

    // 0 while no frame runs
    uint64 AppFrame::GetNumber() {
        return s_RunningNumber;
    }

    // From StartNext on, so all that is updated in the next frame is still to come
    bool AppFrame::IsBeforeUpdates() {
        return s_RunningNumber > s_LastNumber;
    }
}
