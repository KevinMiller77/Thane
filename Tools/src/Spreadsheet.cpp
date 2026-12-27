#include "Spreadsheet.h"

#include <algorithm>

#include <Utils/Logging.h>
#include <Utils/UTF8.h>

namespace Thane {
    // Without it Excel takes the file for one of an old kind, and shows other letters
    static constexpr char s_MarkOfUTF8[] = "\xEF\xBB\xBF";
    static constexpr char s_RowEnd[] = "\r\n";
    static constexpr char s_NeedsQuotes[] = "\",;\t\r\n";
    static constexpr char s_Separators[] = { ',', ';', '\t' };

    static std::string WriteCell(const std::string& words) {
        const bool needsQuotes = words.find_first_of(s_NeedsQuotes) != std::string::npos || words.starts_with(' ') || words.ends_with(' ');
        if (!needsQuotes)
            return words;

        std::string quoted = "\"";
        for (const char letter : words)
            quoted.append(letter == '"' ? 2 : 1, letter);

        return quoted + "\"";
    }

    std::string WriteSpreadsheet(const SpreadsheetRows& rows) {
        std::string contents = s_MarkOfUTF8;
        for (const std::vector<std::string>& row : rows) {
            for (size_t i = 0; i < row.size(); i++)
                contents += (i > 0 ? "," : "") + WriteCell(row[i]);

            contents += s_RowEnd;
        }

        return contents;
    }

    static bool IsUTF8(const std::string& contents) {
        for (size_t i = 0; i < contents.size();) {
            const std::optional<UTF8::Letter> letter = UTF8::ReadLetter(contents, i);
            if (!letter || letter->Value == 0)
                return false;

            i += letter->ByteCount;
        }

        return true;
    }

    // Excel writes a semicolon where a comma is the sign in numbers, such as in German
    static char FindSeparator(const std::string& contents) {
        const std::string firstLine = contents.substr(0, contents.find('\n'));
        return *std::max_element(std::begin(s_Separators), std::end(s_Separators), [&](char one, char other) {
            return std::count(firstLine.begin(), firstLine.end(), one) < std::count(firstLine.begin(), firstLine.end(), other);
        });
    }

    // Nothing if it isn't UTF-8 or a quote never closes. A line end inside of quotes is always one letter
    std::optional<SpreadsheetRows> ReadSpreadsheet(const std::string& contents) {
        if (!IsUTF8(contents)) {
            LOG_ERR("[Texts] The spreadsheet isn't UTF-8, so its letters can't be read. In Excel, save it as CSV UTF-8\n");
            return std::nullopt;
        }

        const char separator = FindSeparator(contents);
        SpreadsheetRows rows;
        std::vector<std::string> row(1);
        bool isInQuotes = false;
        for (size_t i = contents.starts_with(s_MarkOfUTF8) ? sizeof(s_MarkOfUTF8) - 1 : 0; i < contents.size(); i++) {
            const char letter = contents[i];
            const bool isDoubledQuote = isInQuotes && contents.compare(i, 2, "\"\"") == 0;
            if (isDoubledQuote) {
                row.back() += letter;
                i++;
            } else if (letter == '"' && (isInQuotes || row.back().empty())) {
                isInQuotes = !isInQuotes;
            } else if (letter == '\r' && contents.compare(i, 2, s_RowEnd) == 0) {
                continue;
            } else if (letter == separator && !isInQuotes) {
                row.emplace_back();
            } else if (letter == '\n' && !isInQuotes) {
                rows.push_back(row);
                row.assign(1, "");
            } else {
                row.back() += letter;
            }
        }

        if (isInQuotes) {
            LOG_ERR("[Texts] The spreadsheet has a quote that never closes, so nothing in it is read\n");
            return std::nullopt;
        }

        const bool hasLastRow = row.size() > 1 || !row.back().empty();
        if (hasLastRow) {
            LOG_WRN("[Texts] The last row of the spreadsheet has no line end. If the file was cut off, look at its last words\n");
            rows.push_back(row);
        }

        return rows;
    }
}
