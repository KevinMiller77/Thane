#include "EngineAssets.h"

#include <filesystem>

#include <Core/PackagedFiles.h>
#include <Graphics/Shader.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_AssetFolder[] = "ThaneAssets";

    static std::string FindRoot() {
        std::filesystem::path root = PackagedFiles::Find(s_AssetFolder, std::filesystem::u8path(THN_ENGINE_ASSET_DIR));

        std::error_code error;
        if (!std::filesystem::is_directory(root, error))
            LOG_ERR("[EngineAssets] Could not find the engine assets. Looked next to the executable and in %s\n", THN_ENGINE_ASSET_DIR);

        return root.lexically_normal().u8string();
    }

    const std::string& EngineAssets::Root() {
        static std::string root = FindRoot();
        return root;
    }

    std::string EngineAssets::Path(const std::string& relative) {
        return (std::filesystem::u8path(Root()) / std::filesystem::u8path(relative)).u8string();
    }

    std::string EngineAssets::ShaderFilePath(const std::string& name) {
        return Path(name) + Shader::FileExtension();
    }
}
