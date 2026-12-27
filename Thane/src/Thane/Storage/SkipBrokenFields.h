#pragma once

#include <utility>

namespace Thane {
    inline bool s_SkipsBrokenFields = false;

    class SkipBrokenFieldsScope {
    public:
        SkipBrokenFieldsScope() : m_Outer(std::exchange(s_SkipsBrokenFields, true)) {}
        ~SkipBrokenFieldsScope() { s_SkipsBrokenFields = m_Outer; }

    private:
        bool m_Outer;
    };
}
