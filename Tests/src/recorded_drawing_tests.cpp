#include <doctest/doctest.h>

#include <functional>

#include <Thane.h>

#include "drawn_picture.h"

#ifdef THN_PLATFORM_MACOS

using namespace Thane;

namespace {
    const Vec4f s_White = Vec4f(1.0f);
    const Vec4f s_Red = { 1.0f, 0.0f, 0.0f, 1.0f };

    void DrawAll() {
        Renderer2D::PushClip({ { 0.0f, 0.0f }, { 8.0f, 4.0f } });
        Renderer2D::DrawQuad(Vec2f(4.0f, 4.0f), Vec3f(8.0f, 8.0f, 1.0f), Vec3f(), s_White);
        Renderer2D::PopClip();
        Renderer2D::SetOpacity(0.5f);
        Renderer2D::DrawQuad(Vec2f(2.0f, 6.0f), Vec3f(4.0f, 4.0f, 1.0f), Vec3f(), s_Red);
    }

    bool IsClose(const Vec4f& color, float red, float green) {
        return color.X == doctest::Approx(red).epsilon(0.02f) && color.Y == doctest::Approx(green).epsilon(0.02f);
    }
}

TEST_SUITE("Recorded drawing") {
    TEST_CASE("What is recorded is drawn as always, and drawn again it looks the same") {
        if (!DrawnPicture::CanDraw())
            return;

        RecordedDrawing recorded;
        DrawnPicture first(16, 8, [&] { Renderer2D::Record(recorded, DrawAll); });
        DrawnPicture again(16, 8, [&] { Renderer2D::DrawRecorded(recorded, {}, 1.0f); });
        DrawnPicture* pictures[] = { &first, &again };
        for (DrawnPicture* picture : pictures) {
            CHECK(IsClose(picture->GetColor(6, 2), 1.0f, 1.0f));
            CHECK(IsClose(picture->GetColor(6, 6), 0.0f, 0.0f));
            CHECK(IsClose(picture->GetColor(2, 6), 0.5f, 0.0f));
        }
    }

    TEST_CASE("Moved, its cuts move with it, and its opacity is on top of its own") {
        if (!DrawnPicture::CanDraw())
            return;

        RecordedDrawing recorded;
        DrawnPicture first(16, 8, [&] { Renderer2D::Record(recorded, DrawAll); });
        DrawnPicture moved(16, 8, [&] { Renderer2D::DrawRecorded(recorded, { 8.0f, 0.0f }, 0.5f); });
        CHECK(IsClose(moved.GetColor(6, 2), 0.0f, 0.0f));
        CHECK(IsClose(moved.GetColor(14, 2), 0.5f, 0.5f));
        CHECK(IsClose(moved.GetColor(14, 6), 0.0f, 0.0f));
        CHECK(IsClose(moved.GetColor(10, 6), 0.25f, 0.0f));

        DrawnPicture stronger(16, 8, [&] { Renderer2D::DrawRecorded(recorded, {}, 2.0f); });
        CHECK(IsClose(stronger.GetColor(2, 6), 1.0f, 0.0f));
    }

    TEST_CASE("A second recording takes the place of the first, and drawing outside of it isn't kept") {
        if (!DrawnPicture::CanDraw())
            return;

        RecordedDrawing recorded;
        DrawnPicture picture(16, 8, [&] {
            Renderer2D::Record(recorded, DrawAll);
            Renderer2D::Record(recorded, [] { Renderer2D::DrawLine(Vec3f(), Vec3f(1.0f), s_White); });
            DrawAll();
        });
        REQUIRE(recorded.Steps.size() == 2);
        CHECK(std::holds_alternative<RecordedLine>(recorded.Steps[1]));
    }

    TEST_CASE("It has the material that was set before it, and drawn again it leaves the one that is set then") {
        if (!DrawnPicture::CanDraw())
            return;

        const auto findFirst = [](const RecordedDrawing& recorded) { return std::get<RecordedMaterial>(recorded.Steps.at(0)).Used; };
        DrawnPicture picture(16, 8, [&] {
            const Ref<Material> material = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Text)));
            RecordedDrawing with, without;
            Renderer2D::Record(without, DrawAll);
            Renderer2D::SetMaterial(material);
            Renderer2D::Record(with, DrawAll);
            CHECK(findFirst(with) == material);
            CHECK(findFirst(without) == nullptr);

            Renderer2D::SetMaterial(nullptr);
            Renderer2D::DrawRecorded(with, {}, 1.0f);
            Renderer2D::Record(without, DrawAll);
            CHECK(findFirst(without) == nullptr);
        });
    }
}

#endif
