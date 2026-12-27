#pragma once

#include <string>

namespace Thane {
    struct Translation;

    struct FoundWords {
        const std::string* Words = nullptr;

        const Translation* FromTable = nullptr;
        const std::string* Count = nullptr;
    };

    class TextTables {
    public:
        static FoundWords FindWords(const std::string& id, const std::string& wordsBesideID);

        static void Forget();
    };
}
