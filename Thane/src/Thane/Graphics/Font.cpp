#include "Font.h"

#include <Core/EngineAssets.h>
#include <Graphics/DistanceField.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <utility>
#include <vector>

namespace Thane {
    static constexpr char s_DefaultFontPath[] = "fonts/Roboto-Medium.ttf";

    static constexpr float BakeHeight = 64.0f;
    static constexpr int Padding = 8;

    static constexpr uint32_t AtlasSize = 1024;
    static constexpr int PictureGap = 1;
    static constexpr size_t BytesPerPixel = 4;

    static uint16_t KerningKey(char left, char right)
    {
        return (uint16_t)(((uint8_t)left << 8) | (uint8_t)right);
    }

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

        Ref<Font> font = Create(file);
        if (!font)
            LOG_ERR("[Font] Couldn't load %s\n", path.c_str());

        return font;
    }

    Ref<Font> Font::Create(const std::vector<uint8_t>& file)
    {
        stbtt_fontinfo info;
        if (!ReadInfo(file, info)) {
            LOG_ERR("[Font] Not a ttf or otf font\n");
            return nullptr;
        }

        Ref<Font> font = CreateRef<Font>();
        float scale = stbtt_ScaleForPixelHeight(&info, BakeHeight);

        int ascent, descent, lineGap;
        stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
        font->m_Ascent = ascent * scale / BakeHeight;
        font->m_LineHeight = (ascent - descent + lineGap) * scale / BakeHeight;

        AtlasPage page;
        for (char c = FirstChar; c <= LastChar; c++) {
            Glyph& glyph = font->m_Glyphs[c - FirstChar];

            int advance, leftBearing;
            stbtt_GetCodepointHMetrics(&info, c, &advance, &leftBearing);
            glyph.Advance = advance * scale / BakeHeight;

            GlyphBitmap bitmap = DrawDistanceField(info, stbtt_FindGlyphIndex(&info, c), scale);
            glyph.Size = { bitmap.Width / BakeHeight, bitmap.Height / BakeHeight };
            glyph.Offset = { bitmap.X / BakeHeight, -(bitmap.Y + bitmap.Height) / BakeHeight };

            if (!bitmap.Pixels.empty()) {
                glyph.Texture = page.AddIfItFits(bitmap);
                if (!glyph.Texture)
                    LOG_ERR("[Font] There is no room for '%c' in an atlas of %u\n", c, AtlasSize);
            }

            for (char next = FirstChar; next <= LastChar; next++) {
                int kern = stbtt_GetCodepointKernAdvance(&info, c, next);
                if (kern != 0)
                    font->m_Kerning[KerningKey(c, next)] = kern * scale / BakeHeight;
            }
        }

        return font;
    }

    Ref<Font> Font::GetDefault()
    {
        static Ref<Font> s_Default = Create(EngineAssets::Path(s_DefaultFontPath));
        return s_Default;
    }

    const Glyph* Font::GetGlyph(char c) const
    {
        if (c < FirstChar || c > LastChar)
            return nullptr;

        return &m_Glyphs[c - FirstChar];
    }

    float Font::GetKerning(char left, char right) const
    {
        auto it = m_Kerning.find(KerningKey(left, right));
        return it != m_Kerning.end() ? it->second : 0.0f;
    }

}
