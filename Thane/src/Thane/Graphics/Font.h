#pragma once

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Graphics/Texture.h>
#include <Math/Math.h>
#include <Utils/GUID.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Thane {

    class Font;
    class FontAsset;
    struct FontFile;
    struct AtlasPage;

    // Sizes are in ems: at size 1, ascent to descent spans one unit
    struct Glyph
    {
        const Font* Owner = nullptr;
        int Index = 0;

        Vec2f Size = { 0.0f, 0.0f };
        Vec2f Offset = { 0.0f, 0.0f };

        float Advance = 0.0f;
    };

    class Font : public std::enable_shared_from_this<Font>
    {
    public:
        static Ref<Font> Create(const std::string& path);
        static Ref<Font> Create(const Ref<const std::vector<uint8_t>>& file);
        static Ref<Font> GetDefault();

        static constexpr int UsualAtlasSize = 1024;
        static constexpr int SmallestAtlasSize = 256;
        static constexpr int LargestAtlasSize = 16384;

        static constexpr int UsualSharpness = 64;
        static constexpr int SmallestSharpness = 32;
        static constexpr int LargestSharpness = 256;

        static std::vector<std::string> FindProblems(int atlasSize, int sharpness);

        static bool IsFont(const std::vector<uint8_t>& file);

        Font() = default;
        Font(const Font&) = delete;
        Font& operator=(const Font&) = delete;

        const Glyph* GetOwnGlyph(char32_t letter) const;
        const Glyph* GetGlyphOrBox(char32_t letter) const;

        static float GetKerning(const Glyph& left, const Glyph& right);
        static Ref<Texture2D> GetPicture(const Glyph& glyph);

        float GetLineHeight() const { return m_LineHeight; }
        float GetAscent() const { return m_Ascent; }

    THANE_INTERNAL:
        static void UseFallbacks(const std::vector<GUID>& fontAssets);
        static uint64_t GetFallbackRevision();
        static void NoticeChangedFile(const FontAsset& asset);
        static bool UseSettings(int atlasSize, int sharpness);

        static std::vector<uint8_t> DrawDistances(const Glyph& glyph);

    private:
        std::optional<Glyph> ReadGlyph(char32_t letter) const;
        Glyph MeasureGlyph(int index) const;
        Ref<Texture2D> DrawPicture(const Glyph& glyph) const;

        Ref<FontFile> m_File;
        Glyph m_Box;

        mutable std::unordered_map<char32_t, std::optional<Glyph>> m_Glyphs;
        mutable std::unordered_map<uint64_t, float> m_Kerning;
        mutable std::unordered_map<int, Ref<Texture2D>> m_Pictures;
        mutable Ref<AtlasPage> m_Page;

        float m_LineHeight = 1.0f;
        float m_Ascent = 1.0f;
    };

}
