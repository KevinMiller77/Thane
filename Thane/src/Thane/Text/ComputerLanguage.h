#pragma once

#include <string>

namespace Thane {
    std::string GetComputerLanguage();

    std::string ConvertLocaleToCode(const std::string& locale);
}
