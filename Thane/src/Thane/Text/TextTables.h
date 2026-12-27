#pragma once

#include <string>

namespace Thane {
    class TextTables {
    public:
        static const std::string* FindWords(const std::string& id);

        static void Forget();
    };
}
