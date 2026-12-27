#pragma once

#include "RowOrColumn.h"

namespace Thane {
    class Row : public RowOrColumn {
    public:
        Row() : RowOrColumn(X) {}
    };
}
