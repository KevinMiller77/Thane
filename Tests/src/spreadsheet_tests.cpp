#include <doctest/doctest.h>

#include <Spreadsheet.h>

#include "error_log.h"

using namespace Thane;

TEST_SUITE("Spreadsheet") {
    TEST_CASE("It comes back as it was, with every sign that means something in it") {
        const SpreadsheetRows rows = { { "ID", "de" }, { "a,b", "\"x\"" }, { "c;d", " e\nf\t" }, { "", "ä" } };
        CHECK(ReadSpreadsheet(WriteSpreadsheet(rows)) == rows);
    }

    TEST_CASE("Excel's semicolons, tabs, line ends and a last row without an end are read") {
        const SpreadsheetRows expected = { { "ID", "de" }, { "Hi", "Ja, \"du\"\nda" } };
        CHECK(ReadSpreadsheet("\xEF\xBB\xBFID;de\r\nHi;\"Ja, \"\"du\"\"\r\nda\"\r\n") == expected);
        CHECK(ReadSpreadsheet("ID\tde\nHi\t\"Ja, \"\"du\"\"\nda\"") == expected);
    }

    TEST_CASE("One that isn't UTF-8 or has an open quote is an error, and nothing of it is read") {
        const ErrorLog log;
        CHECK_FALSE(ReadSpreadsheet("ID,de\nHi,Gr\xFC\xDF\n"));
        CHECK_FALSE(ReadSpreadsheet("ID,de\nHi,\"open\n"));
        CHECK(log.Errors.size() == 2);
    }
}
