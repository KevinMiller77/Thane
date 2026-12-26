#pragma once

#include <Thane.h>

namespace Art {
    inline const Thane::AssetHandle<Thane::TextureAsset> Icon      = { "IconTexture", "textures/Icon.png" };
    inline const Thane::AssetHandle<Thane::TextureAsset> Tileset   = { "MeadowTexture", "textures/Tileset.png" };

    inline const Thane::AssetHandle<Thane::Flipbook>     IdleSouth = { "PlayerIdleFramesSouth", "textures/MC/Idle/south" };
    inline const Thane::AssetHandle<Thane::Flipbook>     IdleNorth = { "PlayerIdleFramesNorth", "textures/MC/Idle/north" };
    inline const Thane::AssetHandle<Thane::Flipbook>     IdleWest  = { "PlayerIdleFramesWest", "textures/MC/Idle/west" };

    inline const Thane::AssetHandle<Thane::Flipbook>     WalkSouth = { "PlayerWalkFramesSouth", "textures/MC/Walk/south" };
    inline const Thane::AssetHandle<Thane::Flipbook>     WalkNorth = { "PlayerWalkFramesNorth", "textures/MC/Walk/north" };
    inline const Thane::AssetHandle<Thane::Flipbook>     WalkWest  = { "PlayerWalkFramesWest", "textures/MC/Walk/west" };

    inline const Thane::AssetHandle<Thane::ShaderAsset>  Sway      = { "SwayShader", "shaders/Sway" };
    inline const Thane::AssetHandle<Thane::ShaderAsset>  Vignette  = { "VignetteShader", Thane::EngineAssets::Path(Thane::ShaderPaths::Vignette) };

    inline const Thane::AssetHandle<Thane::FontAsset>    TitleFont = { "TitleFont", Thane::EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}
