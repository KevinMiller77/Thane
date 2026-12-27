#pragma once

#include "Widget.h"

namespace Thane {
    class Panel : public Widget {
    protected:
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Panel>(); }
    };
}
