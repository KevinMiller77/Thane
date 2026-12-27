#pragma once

#include "RowOrColumn.h"

namespace Thane {
    class Row : public RowOrColumn {
    public:
        Row() : RowOrColumn(X) {}

    protected:
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Row>(); }
    };
}
