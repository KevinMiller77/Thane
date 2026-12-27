#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Asset/TextureAsset.h>
#include <Core/Ref.h>

inline Ref<Thane::TextureAsset> BlackTexture() {
    const std::string file = "P6 32 32 255\n" + std::string(32 * 32 * 3, '\0');
    Ref<Thane::TextureAsset> texture = CreateRef<Thane::TextureAsset>();
    texture->SetFile(std::vector<uint8_t>(file.begin(), file.end()));

    return texture;
}
