#pragma once

#include <string>
#include <vector>

#include <Core/ThaneInternal.h>

namespace Thane {
    enum class PluralForm { Zero, One, Two, Few, Many, Other };

    class PluralRules {
    public:
        static const std::vector<PluralForm>& GetForms(const std::string& languageCode);

    THANE_INTERNAL:
        static bool AreKnown(const std::string& languageCode);
        static PluralForm FindForm(const std::string& languageCode, const std::string& shownNumber);
    };
}
