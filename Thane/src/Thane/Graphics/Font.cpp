#include "Font.h"

#include <Asset/AssetManager.h>
#include <Asset/FontAsset.h>
#include <Core/EngineAssets.h>
#include <Core/ThaneCommon.h>
#include <Graphics/DistanceField.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/UTF8.h>

#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

namespace Thane {
    Str( FontAtlasSize );
    Str( FontSharpness );

    LogStr( MissingBox,     "The box for missing letters" );
    LogStr( NotInRange,     " must be a whole number of pixels from " );
    LogStr( UpTo,           " to " );
    LogStr( AtLeast,        " must be at least " );
    LogStr( Times,          " times " );
    LogStr( Set,            ". Set " );
    LogStr( RaiseAtlasSize,"a FontAtlasSize above " );
    LogStr( LowerSharpness, "a FontSharpness below " );
    LogStr( Or,             " or " );

    static constexpr char s_DefaultFontPath[] = "fonts/Roboto-Medium.ttf";

    static constexpr float PaddingPerHeight = 1.0f / 8.0f;
    static constexpr int AtlasSizePerSharpness = 4;
    static constexpr int PictureGap = 1;
    static constexpr size_t BytesPerPixel = 4;

    static_assert(Font::SmallestAtlasSize >= Font::UsualSharpness * AtlasSizePerSharpness);
    static_assert(Font::UsualAtlasSize >= Font::LargestSharpness * AtlasSizePerSharpness);

    using DistanceField::Line;

    static int s_AtlasSize = Font::UsualAtlasSize;
    static int s_Sharpness = Font::UsualSharpness;

    static void CheckRange(const std::string& setting, int value, int smallest, int largest, std::vector<std::string>& problems)
    {
        if (value < smallest || value > largest)
            problems.push_back(setting + LogStr::NotInRange + std::to_string(smallest) + LogStr::UpTo + std::to_string(largest));
    }

    std::vector<std::string> Font::FindProblems(int atlasSize, int sharpness)
    {
        std::vector<std::string> problems;
        CheckRange(Str::FontAtlasSize, atlasSize, SmallestAtlasSize, LargestAtlasSize, problems);
        CheckRange(Str::FontSharpness, sharpness, SmallestSharpness, LargestSharpness, problems);

        if (problems.empty() && atlasSize < sharpness * AtlasSizePerSharpness)
            problems.push_back(Str::FontAtlasSize + std::string(LogStr::AtLeast) + std::to_string(AtlasSizePerSharpness) + LogStr::Times + Str::FontSharpness);

        return problems;
    }

    // The atlas size counts for the textures that are begun from now on, the sharpness for the fonts that are opened from now on.
    bool Font::UseSettings(int atlasSize, int sharpness)
    {
        std::vector<std::string> problems = FindProblems(atlasSize, sharpness);
        for (const std::string& problem : problems)
            LOG_ERR("[Font] The sizes %d and %d aren't used. %s\n", atlasSize, sharpness, problem.c_str());

        if (!problems.empty())
            return false;

        s_AtlasSize = atlasSize;
        s_Sharpness = sharpness;

        return true;
    }

    struct GlyphBitmap
    {
        int X = 0, Y = 0;
        int Width = 0, Height = 0;
        std::vector<uint8_t> Pixels;
    };

    struct FontFile
    {
        Ref<const std::vector<uint8_t>> Bytes;
        stbtt_fontinfo Info;

        float Height = 0.0f;
        float Scale = 1.0f;
    };

    // Curves become short lines. How far those are off shrinks with the square of their number, so the root of the height keeps it at the same part of a pixel.
    static std::vector<Line> GetOutline(const FontFile& file, int glyphIndex)
    {
        const int curveSteps = (int)std::ceil(std::sqrt(file.Height));
        const float scale = file.Scale;

        stbtt_vertex* vertices = nullptr;
        int count = stbtt_GetGlyphShape(&file.Info, glyphIndex, &vertices);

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
            for (int step = 1; step <= curveSteps; step++) {
                float t = (float)step / curveSteps;
                float s = 1.0f - t;
                Vec2f to = start * (s * s * s) + control1 * (3.0f * s * s * t) + control2 * (3.0f * s * t * t) + end * (t * t * t);
                lines.push_back({ from, to });
                from = to;
            }
        }

        stbtt_FreeShape(&file.Info, vertices);

        return lines;
    }

    // The place and size the picture will have, without its pixels. Empty for a letter without lines, such as a space.
    static GlyphBitmap MeasureBitmap(const FontFile& file, int glyphIndex)
    {
        int left, top, right, bottom;
        stbtt_GetGlyphBitmapBox(&file.Info, glyphIndex, file.Scale, file.Scale, &left, &top, &right, &bottom);
        if (left == right || top == bottom)
            return {};

        int padding = (int)std::ceil(file.Height * PaddingPerHeight);
        return { left - padding, top - padding, right - left + padding * 2, bottom - top + padding * 2 };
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
        explicit AtlasPage(const Ref<Texture2D>& picture)
            : Size((int)picture->GetWidth()), Picture(picture), Nodes(Size)
        {
            std::vector<uint8_t> empty((size_t)Size * Size * BytesPerPixel, 0);
            Picture->SetData(empty.data(), (uint32_t)empty.size());
            Picture->SetEnlarged(Enlarged::Smooth);

            stbrp_init_target(&Packer, Size, Size, Nodes.data(), (int)Nodes.size());
        }

        // If the graphics card has no room for a texture of this size, all from then on have the usual one.
        static Ref<AtlasPage> Begin()
        {
            Ref<Texture2D> picture = Texture2D::Create(s_AtlasSize, s_AtlasSize);
            if (!picture->IsValid() && s_AtlasSize != Font::UsualAtlasSize) {
                LOG_ERR("[Font] The graphics card can't make a texture of %d x %d, so FontAtlasSize is %d now\n", s_AtlasSize, s_AtlasSize, Font::UsualAtlasSize);
                s_AtlasSize = Font::UsualAtlasSize;
                picture = Texture2D::Create(s_AtlasSize, s_AtlasSize);
            }

            return CreateRef<AtlasPage>(picture);
        }

        Ref<Texture2D> AddIfItFits(const GlyphBitmap& bitmap)
        {
            stbrp_rect rect = {};
            rect.w = bitmap.Width + PictureGap;
            rect.h = bitmap.Height + PictureGap;
            if (!stbrp_pack_rects(&Packer, &rect, 1))
                return nullptr;

            int bottom = Size - rect.y - bitmap.Height;
            Picture->SetPart({ rect.x, bottom, bitmap.Width, bitmap.Height }, ToTexturePixels(bitmap));

            return Picture->GetSubTexture(rect.x, bottom, bitmap.Width, bitmap.Height);
        }

        int Size;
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

        opened->Height = (float)s_Sharpness;
        opened->Scale = stbtt_ScaleForPixelHeight(&opened->Info, opened->Height);

        int ascent, descent, lineGap;
        stbtt_GetFontVMetrics(&opened->Info, &ascent, &descent, &lineGap);

        Ref<Font> font = CreateRef<Font>();
        font->m_File = opened;
        font->m_Ascent = ascent * opened->Scale / opened->Height;
        font->m_LineHeight = (ascent - descent + lineGap) * opened->Scale / opened->Height;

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
    static uint64_t s_FallbackRevision = 0;

    void Font::UseFallbacks(const std::vector<GUID>& fontAssets)
    {
        s_Fallbacks = fontAssets;
        s_LoadedFallbacks.clear();
        s_FallbackRevision++;
    }

    // Who keeps a layout makes it again when this is another number
    uint64_t Font::GetFallbackRevision()
    {
        return s_FallbackRevision;
    }

    void Font::NoticeChangedFile(const FontAsset& asset)
    {
        const bool isFallback = std::any_of(s_LoadedFallbacks.begin(), s_LoadedFallbacks.end(), [&](const Ref<FontAsset>& loaded) { return loaded.get() == &asset; });
        if (isFallback)
            s_FallbackRevision++;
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
        GlyphBitmap bitmap = MeasureBitmap(*m_File, index);
        const float height = m_File->Height;

        Glyph glyph = { .Owner = this, .Index = index };
        glyph.Size = { bitmap.Width / height, bitmap.Height / height };
        glyph.Offset = { bitmap.X / height, -(bitmap.Y + bitmap.Height) / height };
        glyph.Advance = advance * m_File->Scale / height;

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
            known = font.m_Kerning.emplace(pair, kerning * font.m_File->Scale / font.m_File->Height).first;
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

    static std::string NameLetter(const std::unordered_map<char32_t, std::optional<Glyph>>& glyphs, int index)
    {
        for (const auto& [letter, glyph] : glyphs) {
            if (!glyph || glyph->Index != index)
                continue;

            char name[16];
            std::snprintf(name, sizeof(name), "U+%04X", (unsigned int)letter);
            return name;
        }

        return LogStr::MissingBox;
    }

    // Only settings that the project can still change that way.
    static std::string SuggestSettings(int sharpness)
    {
        std::string advice;
        if (s_AtlasSize < Font::LargestAtlasSize)
            advice = LogStr::RaiseAtlasSize + std::to_string(s_AtlasSize);

        if (sharpness > Font::SmallestSharpness)
            advice += (advice.empty() ? "" : LogStr::Or) + std::string(LogStr::LowerSharpness) + std::to_string(sharpness);

        return advice.empty() ? advice : LogStr::Set + advice;
    }

    // One byte for each pixel, as DistanceField::Draw gives them. stb_truetype has this too, but it leaves out the curves of otf fonts.
    std::vector<uint8_t> Font::DrawDistances(const Glyph& glyph)
    {
        const FontFile& file = *glyph.Owner->m_File;
        GlyphBitmap bitmap = MeasureBitmap(file, glyph.Index);

        std::vector<Line> outline = GetOutline(file, glyph.Index);
        const Vec2f corner((float)bitmap.X, (float)bitmap.Y);
        for (Line& line : outline)
            line = { line.Start - corner, line.End - corner };

        return DistanceField::Draw(outline, bitmap.Width, bitmap.Height, file.Height * PaddingPerHeight);
    }

    Ref<Texture2D> Font::DrawPicture(const Glyph& glyph) const
    {
        if (glyph.Size.X == 0.0f)
            return nullptr;

        GlyphBitmap bitmap = MeasureBitmap(*m_File, glyph.Index);
        Ref<Texture2D> picture;

        bool fitsNewPage = std::max(bitmap.Width, bitmap.Height) + PictureGap <= s_AtlasSize;
        if (fitsNewPage) {
            bitmap.Pixels = DrawDistances(glyph);
            picture = m_Page ? m_Page->AddIfItFits(bitmap) : nullptr;

            if (!picture) {
                m_Page = AtlasPage::Begin();
                picture = m_Page->AddIfItFits(bitmap);
            }
        }

        if (!picture)
            LOG_ERR("[Font] %s needs %d x %d pixels, so it isn't drawn%s\n", NameLetter(m_Glyphs, glyph.Index).c_str(), bitmap.Width, bitmap.Height, SuggestSettings((int)m_File->Height).c_str());

        return picture;
    }

}
