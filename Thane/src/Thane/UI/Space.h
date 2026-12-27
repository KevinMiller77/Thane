#pragma once

#include "Widget.h"

namespace Thane {
    class Space : public Widget {
    protected:
        Size GetWantedSize(int axis) const override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Space>(); }
    };
}
