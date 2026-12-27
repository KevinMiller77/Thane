#pragma once

#include "Widget.h"

namespace Thane {
    class Space : public Widget {
    protected:
        Size GetWantedSize(int axis) const override;
    };
}
