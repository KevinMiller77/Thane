#pragma once

#include <filesystem>
#include <vector>

#include <Asset/AssetRegistry.h>
#include <Text/Languages.h>

namespace Thane {
    void CheckTexts(const std::vector<Language>& languages, const std::vector<AssetEntry>& assets, const std::filesystem::path& folder);
}
