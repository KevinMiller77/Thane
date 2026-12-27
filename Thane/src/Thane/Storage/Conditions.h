#pragma once

#include <functional>
#include <map>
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

        int Line = 0;
    };

    struct ConditionMistake {
        int Line = 0;
        std::string Problem;
    };

    class Conditions {
    public:
        using FindValue = std::function<std::optional<Variables::Value>(const std::string& name)>;

        bool AreTrue(const FindValue& findValue) const;

        std::vector<ConditionMistake> FindMistakes(const std::map<std::string, std::optional<Variables::Value>>& valuesByKnownName) const;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    private:
        using AllOf = std::vector<Condition>;

        std::vector<AllOf> m_OneOf;
    };
}
