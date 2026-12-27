#pragma once

#include <Utils/EnumNames.h>

namespace Thane {
    enum class Compare { Greater, GreaterEqual, Less, LessEqual, Equal, NotEqual };

    const EnumNames<Compare>& GetCompareSigns();

    template<typename T>
    bool IsComparisonTrue(const T& value, Compare op, const T& wanted) {
        switch (op) {
            case Compare::Greater:      return value > wanted;
            case Compare::GreaterEqual: return value >= wanted;
            case Compare::Less:         return value < wanted;
            case Compare::LessEqual:    return value <= wanted;
            case Compare::Equal:        return value == wanted;
            case Compare::NotEqual:     return value != wanted;
        }

        return false;
    }
}
