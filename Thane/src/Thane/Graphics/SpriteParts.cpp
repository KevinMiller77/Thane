#include "SpriteParts.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    namespace {
        struct Side {
            float Start;
            float End;
        };

        struct Strip {
            float From;
            float To;

            float FirstPixel;
            float LastPixel;

            Side Source;
        };

        struct Middle {
            Strip Whole;

            float RepeatLength = 0.0f;
            float FirstRepeat = 0.0f;
            float RepeatCount = 0.0f;
        };

        struct Cut {
            Side Box;
            Side Shown;

            Side Border;
            float Pixels;

            float CornerPixelSize;
            float PixelSize;
            BorderMiddle Kind;
        };

        struct Cuts {
            Cut Columns;
            Cut Rows;
        };
    }

    static constexpr float s_SmallPart = 0.001f;

    static Side GetX(const AABB2D& box) { return { box.Min.X, box.Max.X }; }
    static Side GetY(const AABB2D& box) { return { box.Min.Y, box.Max.Y }; }

    static Cuts FindCuts(const Vec2f& pictureSize, const SpriteBorder& border, const AABB2D& box, const SpriteParams& params) {
        const Vec2f size = box.GetSize();
        const AABB2D shown = params.Shown.value_or(box);
        const float pixelSize = std::max(params.PixelSize, 0.0f);

        float cornerPixelSize = pixelSize;
        if (const int bothSides = border.Left + border.Right; bothSides > 0)
            cornerPixelSize = std::min(cornerPixelSize, size.X / (float)bothSides);
        if (const int bothSides = border.Bottom + border.Top; bothSides > 0)
            cornerPixelSize = std::min(cornerPixelSize, size.Y / (float)bothSides);

        return { { GetX(box), GetX(shown), { (float)border.Left, (float)border.Right }, pictureSize.X, cornerPixelSize, pixelSize, border.Middle },
                 { GetY(box), GetY(shown), { (float)border.Bottom, (float)border.Top }, pictureSize.Y, cornerPixelSize, pixelSize, border.Middle } };
    }

    // One pixel looks the same repeated and stretched, so it doesn't repeat. A small rest is given to the last repeat, not to one more
    static Middle FindMiddle(const Cut& cut) {
        const Side pixels = { cut.Border.Start, cut.Pixels - cut.Border.End };
        const float from = cut.Box.Start + cut.Border.Start * cut.CornerPixelSize;
        const float to = cut.Box.End - cut.Border.End * cut.CornerPixelSize;

        Middle middle = { { from, to, pixels.Start, pixels.End, { 0.0f, cut.Pixels } } };
        const float length = (pixels.End - pixels.Start) * cut.PixelSize;
        if (cut.Kind == BorderMiddle::Stretch || pixels.End - pixels.Start <= 1.0f || length <= 0.0f || to <= from)
            return middle;

        const float total = std::max(std::ceil((to - from) / length - s_SmallPart), 1.0f);
        const float end = std::min(std::ceil((cut.Shown.End - from) / length), total);

        middle.Whole.Source = pixels;
        middle.RepeatLength = length;
        middle.FirstRepeat = std::clamp(std::floor((cut.Shown.Start - from) / length), 0.0f, total - 1.0f);
        middle.RepeatCount = std::max(end - middle.FirstRepeat, 0.0f);

        return middle;
    }

    static void AddRepeats(std::vector<Strip>& strips, const Middle& middle) {
        const Strip& whole = middle.Whole;
        const float pixels = whole.LastPixel - whole.FirstPixel;

        for (int i = 0; i < (int)middle.RepeatCount; i++) {
            const float from = whole.From + middle.RepeatLength * (middle.FirstRepeat + (float)i);
            const float rest = whole.To - from;
            const bool isLast = rest <= middle.RepeatLength * (1.0f + s_SmallPart);

            const float to = isLast ? whole.To : from + middle.RepeatLength;
            const float shownPixels = std::min(rest / middle.RepeatLength, 1.0f) * pixels;
            strips.push_back({ from, to, whole.FirstPixel, whole.FirstPixel + shownPixels, whole.Source });
        }
    }

    static void KeepShown(std::vector<Strip>& strips, const Side& shown) {
        std::erase_if(strips, [&](const Strip& strip) { return strip.To <= shown.Start || strip.From >= shown.End; });

        for (Strip& strip : strips) {
            const float pixelsPerUnit = (strip.LastPixel - strip.FirstPixel) / (strip.To - strip.From);
            const float from = std::max(strip.From, shown.Start), to = std::min(strip.To, shown.End);

            strip.LastPixel -= (strip.To - to) * pixelsPerUnit;
            strip.FirstPixel += (from - strip.From) * pixelsPerUnit;
            strip.From = from;
            strip.To = to;
        }
    }

    static std::vector<Strip> CutSide(const Cut& cut) {
        const Middle middle = FindMiddle(cut);
        const Strip& whole = middle.Whole;
        const bool isRepeated = middle.RepeatLength > 0.0f;

        const Side first = { 0.0f, whole.FirstPixel }, last = { whole.LastPixel, cut.Pixels };

        std::vector<Strip> strips;
        if (whole.From > cut.Box.Start)
            strips.push_back({ cut.Box.Start, whole.From, first.Start, first.End, isRepeated ? first : whole.Source });

        if (isRepeated)
            AddRepeats(strips, middle);
        else if (whole.To > whole.From)
            strips.push_back(whole);

        if (cut.Box.End > whole.To)
            strips.push_back({ whole.To, cut.Box.End, last.Start, last.End, isRepeated ? last : whole.Source });

        KeepShown(strips, cut.Shown);

        return strips;
    }

    // At most, and without making them
    float CountSpriteParts(const Vec2f& pictureSize, const SpriteBorder& border, const AABB2D& box, const SpriteParams& params) {
        constexpr float corners = 2.0f;
        const Cuts cuts = FindCuts(pictureSize, border, box, params);

        return (std::max(FindMiddle(cuts.Columns).RepeatCount, 1.0f) + corners) * (std::max(FindMiddle(cuts.Rows).RepeatCount, 1.0f) + corners);
    }

    // In a box too small for the corners they get smaller together
    std::vector<SpritePart> CutSprite(const Vec2f& pictureSize, const SpriteBorder& border, const AABB2D& box, const SpriteParams& params) {
        const Vec2f size = box.GetSize();
        if (size.X <= 0.0f || size.Y <= 0.0f)
            return {};

        const Cuts cuts = FindCuts(pictureSize, border, box, params);
        const std::vector<Strip> columns = CutSide(cuts.Columns), rows = CutSide(cuts.Rows);

        std::vector<SpritePart> parts;
        parts.reserve(columns.size() * rows.size());
        for (const Strip& row : rows) {
            for (const Strip& column : columns) {
                parts.push_back({ { { column.From, row.From }, { column.To, row.To } },
                                  { { column.FirstPixel, row.FirstPixel }, { column.LastPixel, row.LastPixel } },
                                  { { column.Source.Start, row.Source.Start }, { column.Source.End, row.Source.End } } });
            }
        }

        return parts;
    }

    // Sharp pixels stop at the last one that is shown. Smooth ones blend past a cut, but not into what isn't beside them on the screen
    static Side FindLimits(const Side& shown, const Side& source, Enlarged enlarged) {
        constexpr float halfPixel = 0.5f;
        if (enlarged == Enlarged::Smooth)
            return { source.Start + halfPixel, source.End - halfPixel };

        const float first = std::floor(shown.Start + s_SmallPart);
        const float end = std::max(std::ceil(shown.End - s_SmallPart), first + 1.0f);

        return { first + halfPixel, end - halfPixel };
    }

    // At 4.5 real pixels for each one of the picture, some lie exactly between two of them. Without the small shift, each repeat rounds them another way
    SpriteCoords FindSpriteCoords(const SpritePart& part, const Vec2f& pictureSize, const Mat42f& corners, Enlarged enlarged) {
        constexpr float smallShift = 0.01f;
        const Vec2f shift = enlarged == Enlarged::Sharp ? Vec2f(smallShift) : Vec2f();

        auto findCoord = [&](const Vec2f& pixel) {
            return Vec2f(corners[0].X + (corners[2].X - corners[0].X) * pixel.X / pictureSize.X, corners[0].Y + (corners[2].Y - corners[0].Y) * pixel.Y / pictureSize.Y);
        };

        const Side x = FindLimits(GetX(part.Pixels), GetX(part.Source), enlarged);
        const Side y = FindLimits(GetY(part.Pixels), GetY(part.Source), enlarged);
        const Vec2f first = findCoord({ x.Start, y.Start }), last = findCoord({ x.End, y.End });

        const Vec2f from = findCoord(part.Pixels.Min + shift), to = findCoord(part.Pixels.Max + shift);

        return { { from, Vec2f(to.X, from.Y), to, Vec2f(from.X, to.Y) },
                 { { std::min(first.X, last.X), std::min(first.Y, last.Y) }, { std::max(first.X, last.X), std::max(first.Y, last.Y) } } };
    }
}
