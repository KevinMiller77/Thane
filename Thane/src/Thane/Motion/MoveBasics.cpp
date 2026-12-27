#include "MoveBasics.h"

#include <cmath>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( OnDone    );
    Str( OnBlocked );

    // Always false, so that it can end a check
    bool ReportGoneFunction(const char* name, const char* option) {
        LOG_ERR("[Motion] %s of %s can't be called, because the script that gives it is gone, so nothing moves. Let a script that stays give it\n", option, name);
        return false;
    }

    bool CheckMoveTime(const char* name, const std::optional<float>& speed, const std::optional<float>& seconds, const Ease& ease, int times) {
        if (speed && ease != Ease::Linear)
            LOG_ERR("[Motion] %s is given an Ease with a Speed, so it is left out. An even speed has none, it is for Seconds\n", name);

        if (speed.has_value() == seconds.has_value())
            LOG_ERR("[Motion] %s needs either Speed or Seconds, and is given %s, so nothing moves\n", name, speed ? "both" : "none");
        else if (speed && (!std::isfinite(*speed) || *speed <= 0.0f))
            LOG_ERR("[Motion] %s is given the Speed %.2f, so nothing moves. It has to be above 0\n", name, *speed);
        else if (seconds && (!std::isfinite(*seconds) || *seconds < 0.0f))
            LOG_ERR("[Motion] %s is given %.2f Seconds, so nothing moves\n", name, *seconds);
        else if (times < 1)
            LOG_ERR("[Motion] Times of %s is %d, so nothing moves. It has to be 1 or more\n", name, times);
        else
            return true;

        return false;
    }

    bool CheckFunctions(const char* name, const MoveBasics& basics) {
        return CheckFunction(name, Str::OnDone, basics.OnDone) && CheckFunction(name, Str::OnBlocked, basics.OnBlocked);
    }

    bool CheckStopsAt(const char* name, float stopsAt) {
        const bool isDistance = std::isfinite(stopsAt) && stopsAt >= 0.0f;
        if (!isDistance)
            LOG_ERR("[Motion] StopsAt of %s is %.2f, so nothing moves. It is a distance, 0 or more\n", name, stopsAt);

        return isDistance;
    }
}
