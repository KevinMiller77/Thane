#include "Compare.h"

namespace Thane {
    const EnumNames<Compare>& GetCompareSigns() {
        static const EnumNames<Compare> s_Signs = {
            { Compare::Greater,      ">" },
            { Compare::GreaterEqual, ">=" },
            { Compare::Less,         "<" },
            { Compare::LessEqual,    "<=" },
            { Compare::Equal,        "==" },
            { Compare::NotEqual,     "!=" }
        };

        return s_Signs;
    }
}
