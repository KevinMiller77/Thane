#pragma once

#include <optional>
#include <string>
#include <vector>

namespace Thane {
    using SpreadsheetRows = std::vector<std::vector<std::string>>;

    std::string WriteSpreadsheet(const SpreadsheetRows& rows);
    std::optional<SpreadsheetRows> ReadSpreadsheet(const std::string& contents);
}
