#pragma once

#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/Asset.h>

namespace Thane {
    int GetLineInFile(const YAML::Node& node);
    YAML::Node FindFirstWithValue(const YAML::Node& data, const std::string& key);

    struct FileMistake {
        int Line = 0;
        std::string Problem;
    };

    class FileMistakes {
    public:
        explicit FileMistakes(const Asset& owner) : m_Owner(owner) {}

        void Log(const YAML::Node& where, const std::string& problem);
        void Log(const FileMistake& mistake);
        void LogButKeep(const FileMistake& mistake);
        void Remember(const FileMistake& mistake);
        void LogNoID(const YAML::Node& where);
        void LogTwice(const YAML::Node& where, const std::string& name, int firstLine);
        bool LogWrongKeys(const YAML::Node& data, const std::vector<std::string>& known);
        void LogUnknownKey(const YAML::Node& key, const YAML::Node& data, const std::vector<std::string>& known);

        std::string DescribeSaveProblem() const;

    private:
        std::string Describe(const FileMistake& mistake) const;

        const Asset& m_Owner;
        std::string m_First;
    };
}
