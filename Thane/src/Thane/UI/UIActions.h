#pragma once

#include <Actions/ActionSet.h>
#include <Core/Ref.h>
#include <Core/ThaneCommon.h>

namespace Thane {
    Str( UIMove     );
    Str( UIAccept   );
    Str( UIBack     );
    Str( UINext     );
    Str( UIPrevious );
    Str( UIScroll   );

    class UIActions {
    public:
        static Ref<ActionSet> FindSet();
        static Ref<ActionSet> FindSetWithoutBack();
    };
}
