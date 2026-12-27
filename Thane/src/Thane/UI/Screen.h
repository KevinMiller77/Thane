#pragma once

#include <Core/ThaneInternal.h>
#include <Utils/UsedNames.h>

#include "Widget.h"

namespace Thane {
    class Screen : public Widget {
    public:
        Screen();
        ~Screen() override;

    THANE_INTERNAL:
        void Update();

    private:
        UsedNames m_UsedNames;

        friend class Widget;
    };
}
