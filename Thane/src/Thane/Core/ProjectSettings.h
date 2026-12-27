#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Core/InputSettings.h>
#include <Graphics/Font.h>
#include <Math/Math.h>
#include <Physics/CollisionTags.h>
#include <Physics/ShapeGrid2D.h>
#include <Scene/SceneFunction.h>
#include <Text/Languages.h>
#include <UI/UISettings.h>
#include <Utils/GUID.h>

namespace Thane {
    struct ProjectSettings {
        static constexpr uint32_t FormatVersion = 1;
        static constexpr char Extension[] = ".thane";

        std::string Name;

        std::filesystem::path Folder;
        std::filesystem::path AssetFolder = "assets";
        std::filesystem::path RawFolder;

        Vec2i WindowSize = { 1280, 720 };
        GUID Icon;

        std::vector<SceneFunction> Scenes;
        GUID StartScene;

        std::string StartSave;
        std::string PlayerFolder;

        std::vector<GUID> ActionSets;

        CollisionTags Collision;
        float CollisionCellSize = ShapeGrid2D::UsualCellSize;

        InputSettings Input;
        UISettings UI;

        std::vector<Language> Languages;

        std::vector<GUID> FallbackFonts;
        int FontAtlasSize = Font::UsualAtlasSize;
        int FontSharpness = Font::UsualSharpness;

        bool Save(const std::filesystem::path& file) const;
        static std::optional<ProjectSettings> Load(const std::filesystem::path& file, std::string* problem = nullptr);
        static ProjectSettings LoadOrExit(const std::string& builtInProjectPath);
    };
}
