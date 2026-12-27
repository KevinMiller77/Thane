#include <doctest/doctest.h>

#include <vector>

#include <Graphics/SpriteParts.h>

using namespace Thane;

namespace {
    const Vec2f s_Picture = { 10.0f, 8.0f };

    const Mat42f s_Whole = { Vec2f(0.0f, 0.0f), Vec2f(1.0f, 0.0f), Vec2f(1.0f, 1.0f), Vec2f(0.0f, 1.0f) };

    const Mat42f s_ThreePixelsOf16 = { Vec2f(0.5f, 0.75f), Vec2f(0.6875f, 0.75f), Vec2f(0.6875f, 0.5625f), Vec2f(0.5f, 0.5625f) };

    void CheckBox(const AABB2D& box, const AABB2D& wanted) {
        CHECK(box.Min.X == doctest::Approx(wanted.Min.X));
        CHECK(box.Min.Y == doctest::Approx(wanted.Min.Y));
        CHECK(box.Max.X == doctest::Approx(wanted.Max.X));
        CHECK(box.Max.Y == doctest::Approx(wanted.Max.Y));
    }

    void CheckPart(const SpritePart& part, const AABB2D& box, const AABB2D& pixels) {
        CheckBox(part.Box, box);
        CheckBox(part.Pixels, pixels);
    }
}

TEST_SUITE("Sprite parts") {
    TEST_CASE("Without a border the whole picture fills the box") {
        std::vector<SpritePart> parts = CutSprite(s_Picture, {}, { { 5, 5 }, { 105, 25 } }, { .PixelSize = 3.0f });
        REQUIRE(parts.size() == 1);
        CheckPart(parts[0], { { 5, 5 }, { 105, 25 } }, { { 0, 0 }, { 10, 8 } });
    }

    TEST_CASE("Corners keep their size, sides stretch in one direction, the middle in both") {
        std::vector<SpritePart> parts = CutSprite(s_Picture, { .Left = 2, .Right = 3, .Bottom = 1, .Top = 4 }, { { 0, 0 }, { 100, 50 } }, { .PixelSize = 2.0f });
        REQUIRE(parts.size() == 9);
        CheckPart(parts[0], { { 0, 0 }, { 4, 2 } }, { { 0, 0 }, { 2, 1 } });
        CheckPart(parts[1], { { 4, 0 }, { 94, 2 } }, { { 2, 0 }, { 7, 1 } });
        CheckPart(parts[4], { { 4, 2 }, { 94, 42 } }, { { 2, 1 }, { 7, 4 } });
        CheckPart(parts[8], { { 94, 42 }, { 100, 50 } }, { { 7, 4 }, { 10, 8 } });
    }

    TEST_CASE("A side without a border has no part of its own") {
        CHECK(CutSprite(s_Picture, { .Left = 2, .Right = 2 }, { { 0, 0 }, { 100, 50 } }, {}).size() == 3);
    }

    TEST_CASE("In a box too small for them, the corners get smaller together") {
        std::vector<SpritePart> parts = CutSprite(s_Picture, { 4, 4, 2, 2 }, { { 0, 0 }, { 4, 40 } }, {});
        REQUIRE(parts.size() == 6);
        CheckPart(parts[0], { { 0, 0 }, { 2, 1 } }, { { 0, 0 }, { 4, 2 } });
        CheckPart(parts[5], { { 2, 39 }, { 4, 40 } }, { { 6, 6 }, { 10, 8 } });

        parts = CutSprite(s_Picture, { 4, 4, 2, 2 }, { { 0, 0 }, { 40, 2 } }, {});
        REQUIRE(parts.size() == 6);
        CheckPart(parts[0], { { 0, 0 }, { 2, 1 } }, { { 0, 0 }, { 4, 2 } });
    }

    TEST_CASE("A middle that repeats keeps its size, and the last one is cut") {
        SpriteBorder border = { .Left = 2, .Right = 2, .Middle = BorderMiddle::Repeat };
        std::vector<SpritePart> parts = CutSprite({ 10.0f, 1.0f }, border, { { 0, 0 }, { 19, 1 } }, {});
        REQUIRE(parts.size() == 5);
        CheckPart(parts[1], { { 2, 0 }, { 8, 1 } }, { { 2, 0 }, { 8, 1 } });
        CheckPart(parts[3], { { 14, 0 }, { 17, 1 } }, { { 2, 0 }, { 5, 1 } });

        CHECK(CutSprite({ 10.0f, 1.0f }, border, { { 0, 0 }, { 16, 1 } }, {}).size() == 4);
    }

    TEST_CASE("It repeats upwards too, and as large as PixelSize says") {
        SpriteBorder border = { .Bottom = 1, .Top = 1, .Middle = BorderMiddle::Repeat };
        std::vector<SpritePart> parts = CutSprite({ 1.0f, 4.0f }, border, { { 0, 0 }, { 3, 21 } }, { .PixelSize = 3.0f });
        REQUIRE(parts.size() == 5);
        CheckPart(parts[1], { { 0, 3 }, { 3, 9 } }, { { 0, 1 }, { 1, 3 } });
        CheckPart(parts[3], { { 0, 15 }, { 3, 18 } }, { { 0, 1 }, { 1, 2 } });
    }

    TEST_CASE("The last repeat ends where the middle ends, also with a rest too small for one more") {
        SpriteBorder border = { .Left = 1, .Right = 1, .Middle = BorderMiddle::Repeat };
        std::vector<SpritePart> parts = CutSprite({ 5.0f, 1.0f }, border, { { 0, 0 }, { 800.2f, 1 } }, { .PixelSize = 100.0f });
        REQUIRE(parts.size() == 4);
        CheckPart(parts[2], { { 400, 0 }, { 700.2f, 1 } }, { { 1, 0 }, { 4, 1 } });
        CHECK(parts[2].Box.Max.X == parts[3].Box.Min.X);
    }

    TEST_CASE("Only repeats that are shown are made, and they are counted before") {
        SpriteBorder border = { 2, 2, 2, 2, BorderMiddle::Repeat };
        const AABB2D box = { { 0, 0 }, { 6000004, 6000004 } };
        SpriteParams params = { .Shown = AABB2D { { 602, 602 }, { 614, 608 } } };
        std::vector<SpritePart> parts = CutSprite({ 10.0f, 10.0f }, border, box, params);
        REQUIRE(parts.size() == 2);
        CheckPart(parts[0], { { 602, 602 }, { 608, 608 } }, { { 2, 2 }, { 8, 8 } });
        CheckPart(parts[1], { { 608, 602 }, { 614, 608 } }, { { 2, 2 }, { 8, 8 } });
        CHECK(CountSpriteParts({ 10.0f, 10.0f }, border, box, params) == 4.0f * 3.0f);

        params.Shown = AABB2D { { 605, 602 }, { 610, 604 } };
        parts = CutSprite({ 10.0f, 10.0f }, border, box, params);
        REQUIRE(parts.size() == 2);
        CheckPart(parts[0], { { 605, 602 }, { 608, 604 } }, { { 5, 2 }, { 8, 4 } });
        CheckPart(parts[1], { { 608, 602 }, { 610, 604 } }, { { 2, 2 }, { 4, 4 } });

        CHECK(CountSpriteParts({ 6.0f, 6.0f }, border, { { 0, 0 }, { 1924, 1084 } }, {}) == (960.0f + 2.0f) * (540.0f + 2.0f));
        border.Middle = BorderMiddle::Stretch;
        CHECK(CountSpriteParts({ 6.0f, 6.0f }, border, { { 0, 0 }, { 1924, 1084 } }, {}) == 9.0f);
    }

    TEST_CASE("Sharp pixels never come from the part beside it, however large they are") {
        std::vector<SpritePart> parts = CutSprite({ 3.0f, 3.0f }, { 1, 1, 1, 1 }, { { 0, 0 }, { 800, 800 } }, {});
        REQUIRE(parts.size() == 9);
        SpriteCoords coords = FindSpriteCoords(parts[4], { 3.0f, 3.0f }, s_ThreePixelsOf16, Enlarged::Sharp);
        CheckBox(coords.Limits, { { 0.5f + 1.5f / 16.0f, 0.75f - 1.5f / 16.0f }, { 0.5f + 1.5f / 16.0f, 0.75f - 1.5f / 16.0f } });
        CHECK(coords.Corners[0].X == doctest::Approx(0.5f + 1.01f / 16.0f));
        CHECK(coords.Corners[2].Y == doctest::Approx(0.75f - 2.01f / 16.0f));

        parts = CutSprite({ 3.0f, 3.0f }, {}, { { 0, 0 }, { 800, 800 } }, { .Shown = AABB2D { { 0, 0 }, { 500, 800 } } });
        coords = FindSpriteCoords(parts[0], { 3.0f, 3.0f }, s_ThreePixelsOf16, Enlarged::Sharp);
        CheckBox(coords.Limits, { { 0.5f + 0.5f / 16.0f, 0.75f - 2.5f / 16.0f }, { 0.5f + 1.5f / 16.0f, 0.75f - 0.5f / 16.0f } });
    }

    TEST_CASE("Smooth pixels blend over the whole picture, but where the middle repeats each part keeps to its own") {
        SpriteBorder border = { .Left = 1, .Right = 1 };
        const AABB2D box = { { 0, 0 }, { 7, 3 } };
        auto findLimits = [&](int part) {
            return FindSpriteCoords(CutSprite({ 5.0f, 3.0f }, border, box, {})[part], { 5.0f, 3.0f }, s_Whole, Enlarged::Smooth).Limits;
        };

        CheckBox(findLimits(0), { { 0.1f, 0.5f / 3.0f }, { 0.9f, 2.5f / 3.0f } });
        CheckBox(findLimits(1), { { 0.1f, 0.5f / 3.0f }, { 0.9f, 2.5f / 3.0f } });

        border.Middle = BorderMiddle::Repeat;
        CheckBox(findLimits(0), { { 0.1f, 0.5f / 3.0f }, { 0.1f, 2.5f / 3.0f } });
        CheckBox(findLimits(1), { { 0.3f, 0.5f / 3.0f }, { 0.7f, 2.5f / 3.0f } });
        CheckBox(findLimits(2), { { 0.3f, 0.5f / 3.0f }, { 0.7f, 2.5f / 3.0f } });
        CheckBox(findLimits(3), { { 0.9f, 0.5f / 3.0f }, { 0.9f, 2.5f / 3.0f } });
    }

    TEST_CASE("A middle of one pixel is one part, and a size of zero doesn't repeat forever") {
        SpriteBorder border = { 2, 2, 2, 2, BorderMiddle::Repeat };
        CHECK(CutSprite({ 5.0f, 5.0f }, border, { { 0, 0 }, { 500, 500 } }, {}).size() == 9);
        CHECK(CutSprite(s_Picture, border, { { 0, 0 }, { 500, 500 } }, { .PixelSize = 0.0f }).size() == 1);
        CHECK(CutSprite(s_Picture, border, { { 0, 0 }, { 0, 500 } }, {}).empty());
    }

    TEST_CASE("Only what is shown is left, with its part of the picture") {
        std::vector<SpritePart> parts = CutSprite(s_Picture, { .Left = 2, .Right = 2 }, { { 0, 0 }, { 20, 8 } }, { .Shown = AABB2D { { 1, 0 }, { 10, 4 } } });
        REQUIRE(parts.size() == 2);
        CheckPart(parts[0], { { 1, 0 }, { 2, 4 } }, { { 1, 0 }, { 2, 4 } });
        CheckPart(parts[1], { { 2, 0 }, { 10, 4 } }, { { 2, 0 }, { 5, 4 } });

        CHECK(CutSprite(s_Picture, {}, { { 0, 0 }, { 20, 8 } }, { .Shown = AABB2D { { 0, 0 }, { 0, 8 } } }).empty());
    }
}
