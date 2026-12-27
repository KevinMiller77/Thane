#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetRegistry.h>
#include <Text/TextTable.h>

namespace Thane {
    struct FoundText {
        std::string Path;
        std::string Part;
        std::string Speaker;

        std::string ID;
        std::string Words;
        YAML::Node Saved;
    };

    struct LoadedTextTable {
        std::string Path;
        Ref<TextTable> Table;
    };

    struct ProjectTexts {
        std::vector<LoadedTextTable> Tables;

        std::vector<FoundText> Found;
        std::set<std::string> IDsInFields;

        std::vector<std::string> UnreadTables;
        std::vector<std::string> UnreadOthers;
    };

    size_t FindEndOfQuoted(const std::string& contents, size_t start);

    std::vector<FoundText> FindTexts(const AssetEntry& asset, const YAML::Node& data);
    ProjectTexts LoadProjectTexts(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder);
}
