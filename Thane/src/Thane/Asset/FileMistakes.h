#pragma once

#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/Asset.h>

namespace Thane {
    int GetLineInFile(const YAML::Node& node);
    YAML::Node FindFirstWithValue(const YAML::Node& data, const std::string& key);

    class FileMistakes {
    public:
        explicit FileMistakes(const Asset& owner) : m_Owner(owner) {}

        void Log(const YAML::Node& where, const std::string& problem);
        void LogNoID(const YAML::Node& where);
        void LogTwice(const YAML::Node& where, const std::string& name, int firstLine);
        void LogUnknownKey(const YAML::Node& key, const YAML::Node& data, const std::vector<std::string>& known);

        std::string DescribeSaveProblem() const;

    private:
        const Asset& m_Owner;
        std::string m_First;
    };
}
