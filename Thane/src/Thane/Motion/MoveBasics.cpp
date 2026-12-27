#include "MoveBasics.h"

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

    bool CheckFunctions(const char* name, const MoveBasics& basics) {
        return CheckFunction(name, Str::OnDone, basics.OnDone) && CheckFunction(name, Str::OnBlocked, basics.OnBlocked);
    }
}
