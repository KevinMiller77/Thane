#pragma once

#include <string>
#include <vector>

namespace Thane {
    std::vector<std::string> GetComputerLanguages();

    std::string ConvertLocaleToCode(const std::string& locale);
}
