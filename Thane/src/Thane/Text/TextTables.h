#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    struct Translation;

    struct FoundWords {
        const std::string* Words = nullptr;

        const Translation* FromTable = nullptr;
        const std::string* Count = nullptr;
    };

    struct WordsInAllLanguages {
        std::vector<std::string> Words;
        std::string Count;
    };

    class TextTables {
    public:
        static FoundWords FindWords(const std::string& id, const std::string& wordsBesideID);
        static WordsInAllLanguages GetWordsInAllLanguages(const std::string& id);

        static void Forget();
        static uint64_t GetRevision();
    };
}
