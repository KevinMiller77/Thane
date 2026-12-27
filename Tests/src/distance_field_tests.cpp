#include <doctest/doctest.h>

#include <algorithm>

#include <Graphics/DistanceField.h>

using namespace Thane;

namespace {
    using Outline = std::vector<DistanceField::Line>;

    constexpr int s_Padding = 4;

    Outline Join(const std::vector<Vec2f>& corners) {
        Outline outline;
        for (size_t i = 0; i < corners.size(); i++)
            outline.push_back({ corners[i], corners[(i + 1) % corners.size()] });

        return outline;
    }

    Outline Square(const Vec2f& min, const Vec2f& max) { return Join({ min, { max.X, min.Y }, max, { min.X, max.Y } }); }

    Outline TurnedAround(Outline outline) {
        for (DistanceField::Line& line : outline)
            std::swap(line.Start, line.End);

        return outline;
    }

    Outline operator+(Outline first, const Outline& second) {
        first.insert(first.end(), second.begin(), second.end());
        return first;
    }

    struct Picture {
        int Size;
        std::vector<uint8_t> Pixels;

        Picture(const Outline& outline, int size, float padding = s_Padding) : Size(size), Pixels(DistanceField::Draw(outline, size, size, padding)) { REQUIRE(Pixels.size() == (size_t)(size * size)); }

        int At(int x, int y) const { return Pixels[y * Size + x]; }
    };
}

TEST_SUITE("DistanceField") {
    TEST_CASE("A pixel says how far it is from the outline, up to the padding") {
        Picture picture(Square({ 8, 8 }, { 24, 24 }), 32);

        CHECK(picture.At(3, 16) == 0);
        CHECK(picture.At(4, 16) == 16);
        CHECK(picture.At(7, 16) == 112);
        CHECK(picture.At(8, 16) == 144);
        CHECK(picture.At(11, 16) == 240);
        CHECK(picture.At(12, 16) == 255);

        for (int i = 0; i < 32; i++) {
            CHECK(picture.At(i, 16) == picture.At(31 - i, 16));
            CHECK(picture.At(i, 16) == picture.At(16, i));
            CHECK(picture.At(i, 16) == picture.At(16, 31 - i));
        }
    }

    TEST_CASE("Three times as large with three times the padding, the same place has the same value") {
        Picture small(Square({ 8, 8 }, { 24, 24 }), 32);
        Picture large(Square({ 24, 24 }, { 72, 72 }), 96, s_Padding * 3.0f);

        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++)
                CHECK(std::abs(small.At(x, y) - large.At(x * 3 + 1, y * 3 + 1)) <= 1);
        }
    }

    TEST_CASE("Beside a corner the distance is the straight one to it") {
        Picture picture(Square({ 8, 8 }, { 24, 24 }), 32);
        CHECK(picture.At(5, 5) == 14);
        CHECK(picture.At(4, 4) == 0);
    }

    TEST_CASE("A hole is outside, whichever of the two outlines goes around clockwise") {
        Outline ring = Square({ 4, 4 }, { 16, 16 }) + TurnedAround(Square({ 8, 8 }, { 12, 12 }));

        for (const Outline& outline : { ring, TurnedAround(ring) }) {
            Picture picture(outline, 20);
            CHECK(picture.At(10, 10) == 80);
            CHECK(picture.At(6, 10) == 176);
            CHECK(picture.At(13, 10) == 176);
            CHECK(picture.At(10, 6) == 176);
            CHECK(picture.At(17, 10) == 80);
        }
    }

    TEST_CASE("Where two parts of a letter overlap is inside") {
        Picture picture(Square({ 4, 4 }, { 12, 12 }) + Square({ 8, 8 }, { 16, 16 }), 20);
        CHECK(picture.At(10, 10) == 176);
        CHECK(picture.At(5, 5) > 128);
        CHECK(picture.At(14, 14) > 128);
        CHECK(picture.At(14, 5) < 128);
        CHECK(picture.At(5, 14) < 128);
    }

    TEST_CASE("The distance to a slanted line is the shortest one") {
        Picture picture(Join({ { 2, 2 }, { 18, 2 }, { 2, 18 } }), 20);
        CHECK(picture.At(9, 9) == 150);
        CHECK(picture.At(10, 10) == 105);
        CHECK(picture.At(5, 13) == 150);
        CHECK(picture.At(14, 6) == 105);
    }

    TEST_CASE("An outline that sticks out of the picture is cut off, on each side") {
        constexpr int Size = 12;

        Picture left(Square({ -20, -20 }, { 6, 20 }), Size);
        Picture right(Square({ 6, -20 }, { 40, 20 }), Size);
        Picture top(Square({ -20, -20 }, { 20, 6 }), Size);
        Picture bottom(Square({ -20, 6 }, { 20, 40 }), Size);

        for (int i = 0; i < Size; i++) {
            int fromEdge = std::clamp(128 + (i - 6) * 32 + 16, 0, 255);
            int fromOtherSide = std::clamp(128 - (i - 6) * 32 - 16, 0, 255);

            CHECK(right.At(i, 0) == fromEdge);
            CHECK(bottom.At(Size - 1, i) == fromEdge);
            CHECK(left.At(i, Size - 1) == fromOtherSide);
            CHECK(top.At(0, i) == fromOtherSide);
        }
    }

    TEST_CASE("Without an outline everything is outside") {
        Picture picture({}, 3);
        CHECK(std::count(picture.Pixels.begin(), picture.Pixels.end(), 0) == 9);
    }
}
