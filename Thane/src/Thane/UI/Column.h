#pragma once

#include "RowOrColumn.h"

namespace Thane {
    class Column : public RowOrColumn {
    public:
        Column() : RowOrColumn(Y) {}
    };
}
