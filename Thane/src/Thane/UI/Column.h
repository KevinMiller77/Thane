#pragma once

#include "RowOrColumn.h"

namespace Thane {
    class Column : public RowOrColumn {
    public:
        Column() : RowOrColumn(Y) {}

    protected:
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Column>(); }
    };
}
