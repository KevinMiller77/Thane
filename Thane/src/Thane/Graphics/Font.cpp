#include "Font.h"

#include <Asset/AssetManager.h>
#include <Asset/FontAsset.h>
#include <Core/EngineAssets.h>
#include <Graphics/DistanceField.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/UTF8.h>

#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace Thane {
    static constexpr char s_DefaultFontPath[] = "fonts/Roboto-Medium.ttf";

    static constexpr float BakeHeight = 64.0f;
    static constexpr int Padding = 8;

    static constexpr uint32_t AtlasSize = 1024;
    static constexpr int PictureGap = 1;
    static constexpr size_t BytesPerPixel = 4;

    using DistanceField::Line;

    struct GlyphBitmap
    {
        int X = 0, Y = 0;
        int Width = 0, Height = 0;
        std::vector<uint8_t> Pixels;
    };

    static std::vector<Line> GetOutline(const stbtt_fontinfo& info, int glyphIndex, float scale)
    {
        constexpr int CurveSteps = 8;

        stbtt_vertex* vertices = nullptr;
        int count = stbtt_GetGlyphShape(&info, glyphIndex, &vertices);

        std::vector<Line> lines;
        Vec2f pen;

        for (int i = 0; i < count; i++) {
            const stbtt_vertex& vertex = vertices[i];
            Vec2f start = pen;
            Vec2f end(vertex.x * scale, -vertex.y * scale);
            Vec2f control1(vertex.cx * scale, -vertex.cy * scale);
            Vec2f control2(vertex.cx1 * scale, -vertex.cy1 * scale);
            pen = end;

            if (vertex.type == STBTT_vmove)
                continue;

            if (vertex.type == STBTT_vline) {
                lines.push_back({ start, end });
                continue;
            }

            bool hasOneControlPoint = vertex.type == STBTT_vcurve;
            if (hasOneControlPoint) {
                control2 = end + (control1 - end) * (2.0f / 3.0f);
                control1 = start + (control1 - start) * (2.0f / 3.0f);
            }

            Vec2f from = start;
            for (int step = 1; step <= CurveSteps; step++) {
                float t = (float)step / CurveSteps;
                float s = 1.0f - t;
                Vec2f to = start * (s * s * s) + control1 * (3.0f * s * s * t) + control2 * (3.0f * s * t * t) + end * (t * t * t);
                lines.push_back({ from, to });
                from = to;
            }
        }

        stbtt_FreeShape(&info, vertices);

        return lines;
    }

    // The place and size the picture will have, without its pixels. Empty for a letter without lines, such as a space.
    static GlyphBitmap MeasureBitmap(const stbtt_fontinfo& info, int glyphIndex, float scale)
    {
        int left, top, right, bottom;
        stbtt_GetGlyphBitmapBox(&info, glyphIndex, scale, scale, &left, &top, &right, &bottom);
        if (left == right || top == bottom)
            return {};

        return { left - Padding, top - Padding, right - left + Padding * 2, bottom - top + Padding * 2 };
    }

    // stb_truetype has this too, but it leaves out the curves of otf fonts
    static GlyphBitmap DrawDistanceField(const stbtt_fontinfo& info, int glyphIndex, float scale)
    {
        GlyphBitmap bitmap = MeasureBitmap(info, glyphIndex, scale);

        std::vector<Line> outline = GetOutline(info, glyphIndex, scale);
        const Vec2f corner((float)bitmap.X, (float)bitmap.Y);
        for (Line& line : outline)
            line = { line.Start - corner, line.End - corner };

        bitmap.Pixels = DistanceField::Draw(outline, bitmap.Width, bitmap.Height, Padding);

        return bitmap;
    }

    // White, with the distance as alpha. A texture has its bottom row first.
    static std::vector<uint8_t> ToTexturePixels(const GlyphBitmap& bitmap)
    {
        std::vector<uint8_t> pixels(bitmap.Pixels.size() * BytesPerPixel, 255);
        for (int y = 0; y < bitmap.Height; y++) {
            int row = bitmap.Height - 1 - y;
            for (int x = 0; x < bitmap.Width; x++)
                pixels[(row * bitmap.Width + x) * BytesPerPixel + 3] = bitmap.Pixels[y * bitmap.Width + x];
        }

        return pixels;
    }

    struct FontFile
    {
        Ref<const std::vector<uint8_t>> Bytes;
        stbtt_fontinfo Info;
        float Scale = 1.0f;
    };

    struct AtlasPage
    {
        AtlasPage()
            : Picture(Texture2D::Create(AtlasSize, AtlasSize)), Nodes(AtlasSize)
        {
            std::vector<uint8_t> empty(AtlasSize * AtlasSize * BytesPerPixel, 0);
            Picture->SetData(empty.data(), (uint32_t)empty.size());
            Picture->SetEnlarged(Enlarged::Smooth);

            stbrp_init_target(&Packer, AtlasSize, AtlasSize, Nodes.data(), (int)Nodes.size());
        }

        Ref<Texture2D> AddIfItFits(const GlyphBitmap& bitmap)
        {
            stbrp_rect rect = {};
            rect.w = bitmap.Width + PictureGap;
            rect.h = bitmap.Height + PictureGap;
            if (!stbrp_pack_rects(&Packer, &rect, 1))
                return nullptr;

            int bottom = (int)AtlasSize - rect.y - bitmap.Height;
            Picture->SetPart({ rect.x, bottom, bitmap.Width, bitmap.Height }, ToTexturePixels(bitmap));

            return Picture->GetSubTexture(rect.x, bottom, bitmap.Width, bitmap.Height);
        }

        Ref<Texture2D> Picture;
        std::vector<stbrp_node> Nodes;
        stbrp_context Packer;
    };

    static bool ReadInfo(const std::vector<uint8_t>& file, stbtt_fontinfo& info)
    {
        constexpr size_t HeaderSize = 12;
        if (file.size() < HeaderSize)
            return false;

        int offset = stbtt_GetFontOffsetForIndex(file.data(), 0);
        return offset >= 0 && stbtt_InitFont(&info, file.data(), offset);
    }

    bool Font::IsFont(const std::vector<uint8_t>& file)
    {
        stbtt_fontinfo info;
        return ReadInfo(file, info);
    }

    Ref<Font> Font::Create(const std::string& path)
    {
        std::vector<uint8_t> file;
        if (!LoadFile(std::filesystem::u8path(path), file))
            return nullptr;

        Ref<Font> font = Create(CreateRef<const std::vector<uint8_t>>(std::move(file)));
        if (!font)
            LOG_ERR("[Font] Couldn't load %s\n", path.c_str());

        return font;
    }

    Ref<Font> Font::Create(const Ref<const std::vector<uint8_t>>& file)
    {
        Ref<FontFile> opened = CreateRef<FontFile>();
        opened->Bytes = file;
        if (!ReadInfo(*opened->Bytes, opened->Info)) {
            LOG_ERR("[Font] Not a ttf or otf font\n");
            return nullptr;
        }

        opened->Scale = stbtt_ScaleForPixelHeight(&opened->Info, BakeHeight);

        int ascent, descent, lineGap;
        stbtt_GetFontVMetrics(&opened->Info, &ascent, &descent, &lineGap);

        Ref<Font> font = CreateRef<Font>();
        font->m_File = opened;
        font->m_Ascent = ascent * opened->Scale / BakeHeight;
        font->m_LineHeight = (ascent - descent + lineGap) * opened->Scale / BakeHeight;

        constexpr int MissingLetter = 0;
        font->m_Box = font->MeasureGlyph(MissingLetter);

        return font;
    }

    Ref<Font> Font::GetDefault()
    {
        static Ref<Font> s_Default = Create(EngineAssets::Path(s_DefaultFontPath));
        return s_Default;
    }

    // Letters are read the first time somebody asks for them. The glyph stays where it is as long as the font lives.
    const Glyph* Font::GetOwnGlyph(char32_t letter) const
    {
        auto known = m_Glyphs.find(letter);
        if (known == m_Glyphs.end())
            known = m_Glyphs.emplace(letter, ReadGlyph(letter)).first;

        return known->second ? &*known->second : nullptr;
    }

    static std::vector<GUID> s_Fallbacks;
    static std::vector<Ref<FontAsset>> s_LoadedFallbacks;

    void Font::UseFallbacks(const std::vector<GUID>& fontAssets)
    {
        s_Fallbacks = fontAssets;
        s_LoadedFallbacks.clear();
    }

    // Each one is only loaded once no font before it has a letter, because a font with all Chinese letters is large.
    static const Glyph* FindInFallbacks(char32_t letter)
    {
        bool isBrokenByte = letter > UTF8::LastLetter;
        if (isBrokenByte)
            return nullptr;

        for (size_t i = 0; i < s_Fallbacks.size(); i++) {
            if (i == s_LoadedFallbacks.size())
                s_LoadedFallbacks.push_back(AssetManager::Load<FontAsset>(s_Fallbacks[i]));

            const Ref<FontAsset>& asset = s_LoadedFallbacks[i];
            const Glyph* glyph = asset->GetFile().empty() ? nullptr : asset->GetFont()->GetOwnGlyph(letter);
            if (glyph)
                return glyph;
        }

        return nullptr;
    }

    // If this font doesn't have the letter, the project's fallbacks are asked, then the engine's font. What none of them has is a box.
    const Glyph* Font::GetGlyphOrBox(char32_t letter) const
    {
        if (const Glyph* glyph = GetOwnGlyph(letter))
            return glyph;

        if (const Glyph* glyph = FindInFallbacks(letter))
            return glyph;

        Ref<Font> last = GetDefault();
        if (!last)
            return m_File ? &m_Box : nullptr;

        const Glyph* glyph = last->GetOwnGlyph(letter);
        return glyph ? glyph : &last->m_Box;
    }

    // A font without a file has all letters, but they are empty and have no width.
    std::optional<Glyph> Font::ReadGlyph(char32_t letter) const
    {
        if (letter > UTF8::LastLetter)
            return std::nullopt;

        if (!m_File)
            return Glyph { .Owner = this };

        int index = stbtt_FindGlyphIndex(&m_File->Info, (int)letter);
        if (index == 0)
            return std::nullopt;

        return MeasureGlyph(index);
    }

    Glyph Font::MeasureGlyph(int index) const
    {
        int advance, leftBearing;
        stbtt_GetGlyphHMetrics(&m_File->Info, index, &advance, &leftBearing);
        GlyphBitmap bitmap = MeasureBitmap(m_File->Info, index, m_File->Scale);

        Glyph glyph = { .Owner = this, .Index = index };
        glyph.Size = { bitmap.Width / BakeHeight, bitmap.Height / BakeHeight };
        glyph.Offset = { bitmap.X / BakeHeight, -(bitmap.Y + bitmap.Height) / BakeHeight };
        glyph.Advance = advance * m_File->Scale / BakeHeight;

        return glyph;
    }

    // Letters of different fonts have none.
    float Font::GetKerning(const Glyph& left, const Glyph& right)
    {
        const Font& font = *left.Owner;
        if (&font != right.Owner || !font.m_File)
            return 0.0f;

        uint64_t pair = ((uint64_t)left.Index << 32) | (uint32_t)right.Index;
        auto known = font.m_Kerning.find(pair);
        if (known == font.m_Kerning.end()) {
            int kerning = stbtt_GetGlyphKernAdvance(&font.m_File->Info, left.Index, right.Index);
            known = font.m_Kerning.emplace(pair, kerning * font.m_File->Scale / BakeHeight).first;
        }

        return known->second;
    }

    // Drawn the first time it is asked for. Null for a letter without lines, such as a space.
    Ref<Texture2D> Font::GetPicture(const Glyph& glyph)
    {
        const Font& font = *glyph.Owner;
        auto known = font.m_Pictures.find(glyph.Index);
        if (known == font.m_Pictures.end())
            known = font.m_Pictures.emplace(glyph.Index, font.DrawPicture(glyph)).first;

        return known->second;
    }

    Ref<Texture2D> Font::DrawPicture(const Glyph& glyph) const
    {
        if (glyph.Size.X == 0.0f)
            return nullptr;

        GlyphBitmap bitmap = DrawDistanceField(m_File->Info, glyph.Index, m_File->Scale);
        if (std::max(bitmap.Width, bitmap.Height) + PictureGap > (int)AtlasSize) {
            LOG_ERR("[Font] A letter of %d x %d pixels doesn't fit an atlas of %u\n", bitmap.Width, bitmap.Height, AtlasSize);
            return nullptr;
        }

        Ref<Texture2D> picture = m_Page ? m_Page->AddIfItFits(bitmap) : nullptr;
        if (picture)
            return picture;

        m_Page = CreateRef<AtlasPage>();
        return m_Page->AddIfItFits(bitmap);
    }

}
