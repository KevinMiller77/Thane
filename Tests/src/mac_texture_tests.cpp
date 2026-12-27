#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <Metal/Metal.hpp>

#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Graphics/Texture.h>
#include <Platform/Graphics/Metal/MetalTexture2D.h>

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

    struct TextureWithPixels {
        static constexpr int Size = 4;
        using Pixels = std::vector<uint32_t>;

        MTL::Texture* Memory = nullptr;
        Ref<Texture2D> Whole;

        TextureWithPixels(MTL::TextureUsage usage = MTL::TextureUsageShaderRead) {
            MTL::Device* device = MTL::CreateSystemDefaultDevice();
            if (!device)
                return;

            MTL::TextureDescriptor* wanted = MTL::TextureDescriptor::texture2DDescriptor(MTL::PixelFormatRGBA8Unorm, Size, Size, false);
            wanted->setStorageMode(MTL::StorageModeShared);
            wanted->setUsage(usage);
            Memory = device->newTexture(wanted);

            const Pixels empty(Size * Size, 0);
            Memory->replaceRegion(MTL::Region::Make2D(0, 0, Size, Size), 0, empty.data(), Size * sizeof(uint32_t));
            Whole = CreateRef<MetalTexture2D>(Memory, Mat42f { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } });
        }

        ~TextureWithPixels() {
            if (Memory)
                Memory->release();
        }

        Pixels Read() const {
            Pixels pixels(Size * Size);
            Memory->getBytes(pixels.data(), Size * sizeof(uint32_t), MTL::Region::Make2D(0, 0, Size, Size), 0);

            return pixels;
        }
    };

    const std::vector<uint8_t> s_TwoPixels = { 1, 2, 3, 4, 5, 6, 7, 8 };
    constexpr uint32_t First = 0x04030201, Second = 0x08070605;

    TEST_CASE("Filling a part changes its pixels and no others") {
        TextureWithPixels texture;
        if (!texture.Whole)
            return;

        ErrorLog log;
        texture.Whole->SetPart({ 1, 2, 2, 1 }, s_TwoPixels);
        CHECK(texture.Read() == TextureWithPixels::Pixels { 0, 0, 0, 0, 0, 0, 0, 0, 0, First, Second, 0, 0, 0, 0, 0 });

        texture.Whole->SetPart({ 3, 0, 1, 2 }, s_TwoPixels);
        CHECK(texture.Read() == TextureWithPixels::Pixels { 0, 0, 0, First, 0, 0, 0, Second, 0, First, Second, 0, 0, 0, 0, 0 });
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A part of a sub-texture is counted from the corner of the sub-texture") {
        TextureWithPixels texture;
        if (!texture.Whole)
            return;

        Ref<Texture2D> part = texture.Whole->GetSubTexture(1, 2, 3, 2);
        part->SetPart({ 1, 1, 2, 1 }, s_TwoPixels);
        CHECK(texture.Read() == TextureWithPixels::Pixels { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, First, Second });

        ErrorLog log;
        part->SetPart({ 2, 0, 2, 1 }, s_TwoPixels);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("The texture of a framebuffer can't be filled, and neither can a part of it") {
        TextureWithPixels texture(MTL::TextureUsageShaderRead | MTL::TextureUsageRenderTarget);
        if (!texture.Whole)
            return;

        ErrorLog log;
        texture.Whole->SetPart({ 0, 0, 2, 1 }, s_TwoPixels);
        texture.Whole->GetSubTexture(0, 0, 2, 2)->SetPart({ 0, 0, 2, 1 }, s_TwoPixels);

        CHECK(log.Errors.size() == 2);
        CHECK(texture.Read() == TextureWithPixels::Pixels(16, 0));
    }

    TEST_CASE("Filling a part outside the texture, or with the wrong number of pixels, is an error") {
        Ref<Texture2D> texture = Texture2D::Create(4, 4);
        ErrorLog log;

        for (const Recti& part : { Recti { 3, 0, 2, 1 }, Recti { 0, 4, 2, 1 }, Recti { -1, 0, 2, 1 }, Recti { 0, 0, 1, 1 }, Recti { 0, 0, -2, -1 }, Recti { 0, 0, 0, 0 } })
            texture->SetPart(part, std::vector<uint8_t>(2 * 4));

        CHECK(log.Errors.size() == 6);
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
