#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <Asset/AssetRegistry.h>
#include <Text/Languages.h>

namespace Thane {
    struct TranslatedProject {
        std::vector<Language> Languages;
        std::vector<AssetEntry> Assets;
        std::filesystem::path Folder;
    };

    bool WriteTranslation(const TranslatedProject& project, const std::string& code, const std::filesystem::path& file);
    bool ReadTranslation(const TranslatedProject& project, const std::string& code, const std::filesystem::path& file);
}
