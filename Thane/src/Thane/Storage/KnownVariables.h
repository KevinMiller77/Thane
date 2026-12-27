#pragma once

#include <optional>
#include <string>

#include <Storage/KnownVariable.h>

namespace Thane {
    class KnownVariables {
    public:
        static std::optional<Variables::Value> GetValue(const std::string& name, const std::string& scene);

        static void Forget();

    private:
        static const KnownVariable* Find(const std::string& name);
        static Variables::Value GetUsableValue(const std::string& name, const Variables::Value& usual, const Variables::Value* value);
    };
}
