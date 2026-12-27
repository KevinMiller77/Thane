#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/FileMistakes.h>
#include <Storage/Variables.h>
#include <Utils/Compare.h>

namespace Thane {
    struct Condition {
        std::string Name;

        Compare Op = Compare::Equal;
        Variables::Value Value;

        int Line = 0;
    };

    class Conditions {
    public:
        using FindValue = std::function<std::optional<Variables::Value>(const std::string& name)>;

        bool AreTrue(const FindValue& findValue) const;
        bool AreAlwaysTrue() const;

        using KnownNames = std::map<std::string, std::optional<Variables::Value>>;
        std::vector<FileMistake> FindMistakes(const KnownNames& valuesByKnownName) const;
        static std::string DescribeUnknown(const std::string& name, const KnownNames& valuesByKnownName);
        std::string DescribeWrongKind(const std::string& name, const Variables::Value& value) const;

        void Add(const std::string& name, Compare op, const Variables::Value& value);
        void AddOr(const std::string& name, Compare op, const Variables::Value& value);
        std::string FindSaveProblem() const;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    private:
        using AllOf = std::vector<Condition>;

        std::vector<AllOf> m_OneOf;
    };
}
