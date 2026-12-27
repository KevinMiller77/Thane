#pragma once

#include <filesystem>
#include <vector>

#include <Asset/AssetRegistry.h>

namespace Thane {
    bool NameTexts(const std::vector<AssetEntry>& assets, const std::filesystem::path& folder);
}
