#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <Metal/Metal.hpp>

#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Core/EngineAssets.h>
#include <Graphics/Font.h>
#include <Graphics/Texture.h>
#include <Platform/Graphics/Metal/MetalTexture2D.h>
#include <Utils/FileIO.h>

#include <cmath>
#include <map>
#include <tuple>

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

    bool DoOverlap(const Ref<Texture2D>& first, const Ref<Texture2D>& second) {
        Mat42f a = first->GetTexCoords(), b = second->GetTexCoords();
        return a[0].X < b[2].X && b[0].X < a[2].X && a[0].Y < b[2].Y && b[0].Y < a[2].Y;
    }

    Ref<Font> OpenRoboto() { return Font::Create(EngineAssets::Path("fonts/Roboto-Medium.ttf")); }

    TEST_CASE("The picture of a letter is made once, and one without lines has none") {
        Ref<Font> font = OpenRoboto();
        Ref<Texture2D> picture = Font::GetPicture(*font->GetOwnGlyph('g'));
        REQUIRE(picture);
        CHECK(picture->GetEnlarged() == Enlarged::Smooth);

        CHECK(Font::GetPicture(*font->GetOwnGlyph('g')) == picture);
        CHECK_FALSE(Font::GetPicture(*font->GetOwnGlyph(' ')));
        CHECK_FALSE(Font::GetPicture(*Font().GetOwnGlyph('g')));
    }

    TEST_CASE("Letters have places of their own, and a new texture begins when one is full") {
        Ref<Font> font = OpenRoboto();
        std::vector<Ref<Texture2D>> pictures;
        for (char32_t letter = U'!'; letter <= U'~'; letter++)
            pictures.push_back(Font::GetPicture(*font->GetOwnGlyph(letter)));

        for (size_t i = 0; i < pictures.size(); i++) {
            REQUIRE(pictures[i]);
            for (size_t j = 0; j < i; j++)
                CHECK_FALSE(DoOverlap(pictures[i], pictures[j]));
        }

        const Mat42f firstPlace = pictures[0]->GetTexCoords();
        size_t inFirstPlace = 0;
        for (char32_t letter = U'\u00a1'; letter < U'\u0500'; letter++) {
            const Glyph* glyph = font->GetOwnGlyph(letter);
            if (!glyph || glyph->Size.X == 0.0f)
                continue;

            Ref<Texture2D> picture = Font::GetPicture(*glyph);
            REQUIRE(picture);
            inFirstPlace += DoOverlap(picture, pictures[0]);
        }

        CHECK(inFirstPlace > 0);
        CHECK(Font::GetPicture(*font->GetOwnGlyph('!')) == pictures[0]);
        CHECK(pictures[0]->GetTexCoords()[0] == firstPlace[0]);
        CHECK(pictures[0]->GetTexCoords()[2] == firstPlace[2]);
    }

    struct UsualFontsAfter {
        ~UsualFontsAfter() { Font::UseSettings(Font::UsualAtlasSize, Font::UsualSharpness); }
    };

    float GetTextureWidth(const Ref<Texture2D>& picture) {
        Mat42f corners = picture->GetTexCoords();
        return picture->GetWidth() / (corners[2].X - corners[0].X);
    }

    size_t CountTexturesOf(const Font& font) {
        size_t count = 0;
        for (char32_t letter = U'!'; letter <= U'~'; letter++) {
            Vec2f topLeft = Font::GetPicture(*font.GetOwnGlyph(letter))->GetTexCoords()[3];
            bool isFirstInTexture = topLeft == Vec2f(0.0f, 1.0f);
            count += isFirstInTexture;
        }

        return count;
    }

    TEST_CASE("Textures with letters have the size of the project, and hold more letters if they are larger") {
        UsualFontsAfter usual;
        std::map<int, size_t> counts;
        for (int size : { 256, 1024 }) {
            REQUIRE(Font::UseSettings(size, 64));

            Ref<Font> font = OpenRoboto();
            CHECK(GetTextureWidth(Font::GetPicture(*font->GetOwnGlyph('g'))) == doctest::Approx(size));
            counts[size] = CountTexturesOf(*font);
        }

        CHECK(counts[1024] == 1);
        CHECK(counts[256] > 1);
    }

    TEST_CASE("A sharper letter has more pixels, and is as large and as far from the next one as before") {
        UsualFontsAfter usual;
        Ref<Font> font = OpenRoboto();
        const Glyph* glyph = font->GetOwnGlyph('g');
        Ref<Texture2D> picture = Font::GetPicture(*glyph);

        for (int sharpness : { 32, 100, 256 }) {
            REQUIRE(Font::UseSettings(1024, sharpness));
            Ref<Font> other = OpenRoboto();
            const Glyph* otherGlyph = other->GetOwnGlyph('g');
            Ref<Texture2D> otherPicture = Font::GetPicture(*otherGlyph);

            CHECK(otherPicture->GetWidth() == doctest::Approx(otherGlyph->Size.X * sharpness));
            CHECK(otherPicture->GetHeight() == doctest::Approx(otherGlyph->Size.Y * sharpness));

            const float rounding = 4.0f / std::min(sharpness, Font::UsualSharpness);
            CHECK(std::abs(otherGlyph->Size.X - glyph->Size.X) < rounding);
            CHECK(std::abs(otherGlyph->Size.Y - glyph->Size.Y) < rounding);
            CHECK(std::abs(otherGlyph->Offset.X - glyph->Offset.X) < rounding);
            CHECK(std::abs(otherGlyph->Offset.Y - glyph->Offset.Y) < rounding);

            CHECK(otherGlyph->Advance == doctest::Approx(glyph->Advance));
            CHECK(Font::GetKerning(*other->GetOwnGlyph('A'), *other->GetOwnGlyph('V')) == doctest::Approx(Font::GetKerning(*font->GetOwnGlyph('A'), *font->GetOwnGlyph('V'))));
            CHECK(other->GetLineHeight() == doctest::Approx(font->GetLineHeight()));
            CHECK(other->GetAscent() == doctest::Approx(font->GetAscent()));
        }

        CHECK(Font::GetPicture(*font->GetOwnGlyph('g')) == picture);
    }

    struct Distances {
        const Glyph& Letter;
        float Sharpness;

        std::vector<uint8_t> Pixels = Font::DrawDistances(Letter);
        int Width = (int)std::lround(Letter.Size.X * Sharpness);
        int Height = (int)std::lround(Letter.Size.Y * Sharpness);

        Vec2f GetPlace(int x, int y) const {
            return Letter.Offset + Vec2f((x + 0.5f) / Sharpness, Letter.Size.Y - (y + 0.5f) / Sharpness);
        }

        int GetAt(const Vec2f& place) const {
            Vec2f inside = place - Letter.Offset;
            int x = std::clamp((int)(inside.X * Sharpness), 0, Width - 1);
            int y = std::clamp((int)((Letter.Size.Y - inside.Y) * Sharpness), 0, Height - 1);
            return Pixels[y * Width + x];
        }
    };

    TEST_CASE("A place beside the outline has the same distance at each sharpness, so bold letters keep their weight") {
        UsualFontsAfter usual;
        for (int sharpness : { 32, 64, 100 }) {
            REQUIRE(Font::UseSettings(1024, sharpness));
            Ref<Font> font = OpenRoboto();
            REQUIRE(Font::UseSettings(1024, 256));
            Ref<Font> sharpest = OpenRoboto();

            Distances letter { *font->GetOwnGlyph('g'), (float)sharpness };
            Distances sharp { *sharpest->GetOwnGlyph('g'), 256.0f };
            REQUIRE(letter.Pixels.size() == (size_t)letter.Width * letter.Height);

            int largest = 0;
            for (int y = 0; y < letter.Height; y++) {
                for (int x = 0; x < letter.Width; x++)
                    largest = std::max(largest, std::abs(letter.Pixels[y * letter.Width + x] - sharp.GetAt(letter.GetPlace(x, y))));
            }

            const int roundedPlace = 8;
            CHECK(largest <= roundedPlace);
        }
    }

    TEST_CASE("Sizes that don't work, alone or together, aren't used") {
        UsualFontsAfter usual;
        for (auto [size, sharpness] : { std::pair { 16384, 256 }, { 1024, 256 }, { 256, 32 }, { 256, 64 } })
            CHECK(Font::UseSettings(size, sharpness));

        const std::tuple<int, int, const char*> mistakes[] = {
            { 0, 64, "FontAtlasSize must be a whole number of pixels from 256 to 16384" },
            { 255, 32, "FontAtlasSize must be a whole number of pixels from 256 to 16384" },
            { 16385, 64, "FontAtlasSize must be a whole number of pixels from 256 to 16384" },
            { 1024, 31, "FontSharpness must be a whole number of pixels from 32 to 256" },
            { 2048, 257, "FontSharpness must be a whole number of pixels from 32 to 256" },
            { 256, 65, "FontAtlasSize must be at least 4 times FontSharpness" }
        };

        for (const auto& [size, sharpness, problem] : mistakes) {
            ErrorLog log;
            CHECK_FALSE(Font::UseSettings(size, sharpness));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(problem) != std::string::npos);
        }

        CHECK(GetTextureWidth(Font::GetPicture(*OpenRoboto()->GetOwnGlyph('g'))) == doctest::Approx(256));
    }

    Ref<Font> OpenFontWithHugeLetters(int ascent = 300) {
        std::vector<uint8_t> file;
        REQUIRE(LoadFile(std::filesystem::u8path(EngineAssets::Path("fonts/Roboto-Medium.ttf")), file));

        const std::string name = "hhea";
        auto entry = std::search(file.begin(), file.end(), name.begin(), name.end());
        REQUIRE(entry != file.end());
        size_t table = entry[8] << 24 | entry[9] << 16 | entry[10] << 8 | entry[11];

        const std::vector<uint8_t> ascentAndDescent = { (uint8_t)(ascent >> 8), (uint8_t)ascent, 0, 0 };
        std::copy(ascentAndDescent.begin(), ascentAndDescent.end(), file.begin() + table + 4);

        return Font::Create(CreateRef<const std::vector<uint8_t>>(file));
    }

    TEST_CASE("The error for a letter that is larger than the texture names the letter and the settings") {
        UsualFontsAfter usual;
        REQUIRE(Font::UseSettings(256, 64));
        Ref<Font> font = OpenFontWithHugeLetters();
        CHECK(Font::GetPicture(*font->GetOwnGlyph('.')));

        ErrorLog log;
        CHECK_FALSE(Font::GetPicture(*font->GetOwnGlyph('W')));
        CHECK_FALSE(Font::GetPicture(*font->GetOwnGlyph('W')));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("U+0057") != std::string::npos);
        CHECK(log.Errors[0].find("FontAtlasSize") != std::string::npos);
        CHECK(log.Errors[0].find("FontSharpness") != std::string::npos);

        REQUIRE(Font::UseSettings(1024, 64));
        CHECK(Font::GetPicture(*OpenFontWithHugeLetters()->GetOwnGlyph('W')));
    }

    TEST_CASE("The error for a letter that is too large only names a setting that has room left") {
        UsualFontsAfter usual;
        ErrorLog log;

        REQUIRE(Font::UseSettings(256, 32));
        CHECK_FALSE(Font::GetPicture(*OpenFontWithHugeLetters(100)->GetOwnGlyph('W')));
        REQUIRE(Font::UseSettings(16384, 64));
        CHECK_FALSE(Font::GetPicture(*OpenFontWithHugeLetters(5)->GetOwnGlyph('W')));

        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Set a FontAtlasSize above 256\n") != std::string::npos);
        CHECK(log.Errors[1].find("Set a FontSharpness below 64\n") != std::string::npos);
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
