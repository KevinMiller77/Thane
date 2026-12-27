#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Graphics/Texture.h>

#include "error_log.h"

using namespace Thane;

TEST_SUITE("Texture on the Mac") {
    TEST_CASE("All parts of a texture are enlarged the same way") {
        Ref<Texture2D> texture = Texture2D::Create(8, 4);
        Ref<Texture2D> before = texture->GetSubTexture(0, 0, 4, 4);
        CHECK(before->GetEnlarged() == Enlarged::Sharp);

        texture->SetEnlarged(Enlarged::Smooth);
        CHECK(before->GetEnlarged() == Enlarged::Smooth);
        CHECK(texture->GetSubTexture(4, 0, 4, 4)->GetEnlarged() == Enlarged::Smooth);
        CHECK(Texture2D::Create(8, 4)->GetEnlarged() == Enlarged::Sharp);
    }

    TEST_CASE("A sprite follows its texture, also when that changes later") {
        Ref<TextureAsset> texture = CreateRef<TextureAsset>();
        texture->SetEnlarged(Enlarged::Smooth);

        Ref<Sprite> sprite = Sprite::Create(texture);
        CHECK(sprite->GetTexture()->GetEnlarged() == Enlarged::Smooth);

        texture->SetEnlarged(Enlarged::Sharp);
        CHECK(sprite->GetTexture()->GetEnlarged() == Enlarged::Sharp);
    }

    TEST_CASE("Smooth sampling stays inside the part, sharp and repeated pictures have no limit") {
        Ref<Texture2D> texture = Texture2D::Create(8, 4);
        Ref<Texture2D> part = texture->GetSubTexture(4, 1, 2, 2);
        CHECK(part->GetSampleLimits(1.0f).Min.X < -1000.0f);
        CHECK(part->GetSampleLimits(1.0f).Max.Y > 1000.0f);

        texture->SetEnlarged(Enlarged::Smooth);
        CHECK(texture->GetSampleLimits(1.0f).Min == Vec2f(0.0625f, 0.125f));
        CHECK(texture->GetSampleLimits(1.0f).Max == Vec2f(0.9375f, 0.875f));
        CHECK(texture->GetSampleLimits(2.0f).Min.X < -1000.0f);
        CHECK(texture->GetSampleLimits(2.0f).Max.Y > 1000.0f);

        CHECK(part->GetSampleLimits(1.0f).Min == Vec2f(0.5625f, 0.375f));
        CHECK(part->GetSampleLimits(1.0f).Max == Vec2f(0.6875f, 0.625f));

        AABB2D onePixel = texture->GetSubTexture(4, 1, 1, 1)->GetSampleLimits(1.0f);
        CHECK(onePixel.Min == onePixel.Max);
    }

    TEST_CASE("The border of a sprite whose picture is missing isn't called too wide") {
        ErrorLog log;
        Ref<Sprite> sprite = Sprite::Create(nullptr);
        sprite->SetBorder({ 4, 4, 4, 4 });

        CHECK(sprite->GetBorder() == SpriteBorder { 4, 4, 4, 4 });
        CHECK(std::none_of(log.Errors.begin(), log.Errors.end(), [](const std::string& error) { return error.find("border") != std::string::npos; }));
    }
}

#endif
