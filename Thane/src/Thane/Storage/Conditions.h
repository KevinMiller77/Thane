#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <Storage/Variables.h>
#include <Utils/Compare.h>

namespace Thane {
    struct Condition {
        std::string Name;

        Compare Op = Compare::Equal;
        Variables::Value Value;
    };

    class Conditions {
    public:
        using FindValue = std::function<std::optional<Variables::Value>(const std::string& name)>;

        bool AreTrue(const FindValue& findValue) const;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    private:
        using AllOf = std::vector<Condition>;

        std::vector<AllOf> m_OneOf;
    };
}
