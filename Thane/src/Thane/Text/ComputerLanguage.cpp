#include "ComputerLanguage.h"

#include <algorithm>

namespace Thane {
    static constexpr char s_BehindCode[] = ".@";

    // pt_BR.UTF-8 is pt-BR
    std::string ConvertLocaleToCode(const std::string& locale) {
        std::string code = locale.substr(0, locale.find_first_of(s_BehindCode));
        std::replace(code.begin(), code.end(), '_', '-');

        return code;
    }
}
