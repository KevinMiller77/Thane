#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <Core/ThaneInternal.h>

namespace Thane {
    struct Language {
        std::string Code;
        std::string Name;

        std::string DecimalPoint = ".";
        std::string Thousands = "";

        bool operator==(const Language& other) const = default;
    };

    struct LanguageChanged {};

    class Languages {
    public:
        static void Set(const std::string& code);

        static const Language& GetCurrent();
        static const std::vector<Language>& GetAll();

        static std::vector<std::string> FindProblems(const std::vector<Language>& languages);

    THANE_INTERNAL:
        static bool Use(const std::vector<Language>& languages, const std::vector<std::string>& computerLanguages);

        static size_t GetCurrentIndex();
        static std::optional<size_t> FindIndex(const std::string& code);
        static const std::string& FindClosestCode(const std::string& code);
    };
}
