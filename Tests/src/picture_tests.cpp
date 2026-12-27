#include <doctest/doctest.h>

#include <filesystem>
#include <limits>
#include <string>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "drawn_picture.h"
#include "error_log.h"
#include "temp_folder.h"
#include "widget_box.h"

using namespace Thane;

namespace {
    struct Shown : Picture {
        using Picture::FindPictureBox;
        using Picture::GetShownSprite;
        using Picture::Picture;
    };

    struct Counted : Widget {
        Live<int> Value = 0;
        int Updates = 0;
        bool RemovesItself = false;

        Fields( Value );

    protected:
        void OnUpdate(float seconds) override {
            Updates++;
            if (RemovesItself)
                Remove();
        }
    };

    Ref<Sprite> MakeSprite(int width, int height) { return Sprite::Create(nullptr, Recti { 0, 0, width, height }); }

    struct Page {
        void RunFrame(float seconds = 0.0f) {
            Window.Update(seconds);
            Window.LayOut({ 1000.0f, 500.0f });
        }

        Vec2f FindSize(const Widget& widget) {
            RunFrame();
            return widget.GetBox().GetSize();
        }

        Screen Window;
    };
}

TEST_SUITE("Picture") {
    TEST_CASE("It is as big as its pixels, and with one side given the other follows") {
        Page page;
        Shown& picture = page.Window.Add<Shown>(MakeSprite(32, 16));
        CHECK(page.FindSize(picture) == Vec2f(32.0f, 16.0f));

        picture.PixelSize = 3.0f;
        CHECK(page.FindSize(picture) == Vec2f(96.0f, 48.0f));

        picture.Width = 200.0f;
        CHECK(page.FindSize(picture) == Vec2f(200.0f, 100.0f));

        picture.Width = Thane::Size::Content();
        picture.Height = 32.0f;
        CHECK(page.FindSize(picture) == Vec2f(64.0f, 32.0f));

        picture.Height = Thane::Size::Content();
        picture.MaxHeight = 24.0f;
        CHECK(page.FindSize(picture) == Vec2f(48.0f, 24.0f));
    }

    TEST_CASE("It keeps its shape in any box, unless it stretches or has a border") {
        const AABB2D box = { { 0.0f, 0.0f }, { 100.0f, 100.0f } };
        Page page;
        const Ref<Sprite> sprite = MakeSprite(32, 16);
        Shown& picture = page.Window.Add<Shown>(sprite);
        page.RunFrame();
        CHECK(picture.FindPictureBox(box).Min == Vec2f(0.0f, 25.0f));
        CHECK(picture.FindPictureBox(box).Max == Vec2f(100.0f, 75.0f));

        picture.Stretches = true;
        CHECK(picture.FindPictureBox(box).Max == Vec2f(100.0f, 100.0f));

        picture.Stretches = false;
        SpriteBorder border;
        border.Left = border.Right = border.Bottom = border.Top = 4;
        sprite->SetBorder(border);
        CHECK(picture.FindPictureBox(box).Max == Vec2f(100.0f, 100.0f));
    }

    TEST_CASE("A flipbook plays, and stays on its last frame when it doesn't loop") {
        Page page;
        const Ref<Sprite> frames[] = { MakeSprite(8, 8), MakeSprite(16, 16) };
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        flipbook->AddFrame(frames[0], 2);
        flipbook->AddFrame(frames[1]);

        Shown& picture = page.Window.Add<Shown>(flipbook);
        picture.FramesPerSecond = 4.0f;
        page.RunFrame(0.25f);
        CHECK(picture.GetShownSprite() == frames[0]);
        CHECK(picture.GetBox().GetSize().X == 16.0f);
        page.RunFrame(0.25f);
        CHECK(picture.GetShownSprite() == frames[0]);
        page.RunFrame(0.25f);
        CHECK(picture.GetShownSprite() == frames[1]);
        CHECK(picture.GetBox().GetSize().X == 16.0f);
        page.RunFrame(0.25f);
        CHECK(picture.GetShownSprite() == frames[0]);

        picture.Loops = false;
        page.RunFrame(10.0f);
        CHECK(picture.GetShownSprite() == frames[1]);
        picture.Restart();
        CHECK(picture.GetShownSprite() == frames[0]);
    }

    TEST_CASE("Another flipbook starts from its beginning, and none shows the sprite again") {
        Page page;
        const Ref<Sprite> sprite = MakeSprite(8, 8);
        Ref<Flipbook> walk = CreateRef<Flipbook>(), jump = CreateRef<Flipbook>();
        for (const Ref<Flipbook>& flipbook : { walk, jump }) {
            flipbook->AddFrame(MakeSprite(16, 16));
            flipbook->AddFrame(MakeSprite(32, 32));
        }

        bool isJumping = false;
        Shown& picture = page.Window.Add<Shown>(sprite);
        picture.Flipbook = [&] { return AssetRef<Flipbook>(isJumping ? jump : walk); };
        page.RunFrame();
        page.RunFrame(1.5f / picture.FramesPerSecond);
        CHECK(picture.GetShownSprite() == walk->GetSprite(1));

        isJumping = true;
        page.RunFrame(1.5f / picture.FramesPerSecond);
        CHECK(picture.GetShownSprite() == jump->GetSprite(0));

        picture.Flipbook = AssetRef<Flipbook>();
        page.RunFrame();
        CHECK(picture.GetShownSprite() == sprite);
    }

    TEST_CASE("Another speed goes on from the frame that is seen, and so does another Loops") {
        Page page;
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        for (int i = 0; i < 4; i++)
            flipbook->AddFrame(MakeSprite(8, 8));

        Shown& picture = page.Window.Add<Shown>(flipbook);
        picture.FramesPerSecond = 1.0f;
        page.RunFrame();
        page.RunFrame(101.5f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(1));

        picture.FramesPerSecond = 2.0f;
        page.RunFrame();
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(1));
        page.RunFrame(0.25f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(2));

        picture.Loops = false;
        page.RunFrame();
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(2));
        page.RunFrame(100.0f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(3));

        picture.Loops = true;
        page.RunFrame(0.75f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(1));

        picture.FramesPerSecond = -2.0f;
        page.RunFrame(1.0f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(3));
    }

    TEST_CASE("A speed that isn't a number stops it only as long as it is set") {
        Page page;
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        for (int i = 0; i < 3; i++)
            flipbook->AddFrame(MakeSprite(8, 8));

        Shown& picture = page.Window.Add<Shown>(flipbook);
        SUBCASE("Looping") { picture.Loops = true; }
        SUBCASE("Once") { picture.Loops = false; }
        picture.FramesPerSecond = 1.0f;
        page.RunFrame();
        page.RunFrame(1.0f);

        for (float speed : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() }) {
            picture.FramesPerSecond = speed;
            page.RunFrame(1.0f);
            CHECK(picture.GetShownSprite() == flipbook->GetSprite(1));
        }

        picture.FramesPerSecond = 1.0f;
        page.RunFrame(1.0f);
        CHECK(picture.GetShownSprite() == flipbook->GetSprite(2));
    }

    TEST_CASE("A flipbook that changes while it plays is measured again") {
        Page page;
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        flipbook->AddFrame(MakeSprite(8, 8));

        Shown& picture = page.Window.Add<Shown>(flipbook);
        CHECK(page.FindSize(picture) == Vec2f(8.0f, 8.0f));

        flipbook->AddFrame(MakeSprite(16, 24));
        CHECK(page.FindSize(picture) == Vec2f(16.0f, 24.0f));
    }

    TEST_CASE("All frames have one scale and are lined up by their pivots") {
        Page page;
        const Ref<Sprite> low = MakeSprite(8, 8), high = MakeSprite(8, 16);
        low->SetPivot({ 4.0f, 0.0f });
        high->SetPivot({ 4.0f, 0.0f });
        Ref<Flipbook> flipbook = CreateRef<Flipbook>();
        flipbook->AddFrame(low);
        flipbook->AddFrame(high);

        Shown& picture = page.Window.Add<Shown>(flipbook);
        picture.FramesPerSecond = 1.0f;
        CHECK(page.FindSize(picture) == Vec2f(8.0f, 16.0f));

        const AABB2D box = { { 0.0f, 0.0f }, { 32.0f, 32.0f } };
        CHECK(picture.FindPictureBox(box).Min == Vec2f(8.0f, 0.0f));
        CHECK(picture.FindPictureBox(box).Max == Vec2f(24.0f, 16.0f));

        page.RunFrame(1.0f);
        CHECK(picture.GetBox().GetSize() == Vec2f(8.0f, 16.0f));
        CHECK(picture.FindPictureBox(box).Min == Vec2f(8.0f, 0.0f));
        CHECK(picture.FindPictureBox(box).Max == Vec2f(24.0f, 32.0f));
    }

    TEST_CASE("Its own limits make it smaller or larger, and the room of its parent doesn't") {
        Page page;
        Row& row = page.Window.Add<Row>();
        row.Width = 100.0f;
        row.Add<Shown>(MakeSprite(100, 50));
        Shown& second = row.Add<Shown>(MakeSprite(100, 50));
        second.MaxWidth = 200.0f;
        CHECK(page.FindSize(second) == Vec2f(100.0f, 50.0f));

        second.Padding = 5.0f;
        second.MaxWidth = 60.0f;
        CHECK(page.FindSize(second) == Vec2f(60.0f, 35.0f));

        Shown& wide = page.Window.Add<Shown>(MakeSprite(32, 16));
        wide.MinWidth = 64.0f;
        CHECK(page.FindSize(wide) == Vec2f(64.0f, 32.0f));

        Shown& high = page.Window.Add<Shown>(MakeSprite(32, 16));
        high.MinHeight = 64.0f;
        CHECK(page.FindSize(high) == Vec2f(128.0f, 64.0f));
    }

    TEST_CASE("Without a PixelSize it takes no room, but keeps its shape in a given one") {
        Page page;
        Shown& picture = page.Window.Add<Shown>(MakeSprite(32, 16));
        picture.PixelSize = 0.0f;
        CHECK(page.FindSize(picture) == Vec2f());

        picture.Width = 64.0f;
        CHECK(page.FindSize(picture) == Vec2f(64.0f, 32.0f));

        const AABB2D box = { { 0.0f, 0.0f }, { 100.0f, 100.0f } };
        CHECK(picture.FindPictureBox(box).GetSize() == Vec2f(100.0f, 50.0f));
    }

    TEST_CASE("A flipbook that couldn't be loaded leaves its place to the sprite") {
        Page page;
        const Ref<Sprite> sprite = MakeSprite(8, 8);
        Ref<Flipbook> broken = CreateRef<Flipbook>();
        broken->MarkAsNotLoaded();

        Shown& picture = page.Window.Add<Shown>(sprite);
        picture.Flipbook = AssetRef<Flipbook>(broken);
        page.RunFrame();
        CHECK(picture.GetShownSprite() == sprite);
    }

    TEST_CASE("A widget that is removed by its own value isn't updated, and one can remove itself there") {
        Page page;
        Counted& byValue = page.Window.Add<Counted>();
        byValue.Value = [&] {
            byValue.Remove();
            return 1;
        };
        Counted& byItself = page.Window.Add<Counted>();
        byItself.RemovesItself = true;
        Counted& inside = byItself.Add<Counted>();
        Counted& after = page.Window.Add<Counted>();

        page.Window.Update(0.0f);
        CHECK(byValue.Updates == 0);
        CHECK(byItself.Updates == 1);
        CHECK(inside.Updates == 0);
        CHECK(after.Updates == 1);

        page.RunFrame();
        CHECK(after.Updates == 2);
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("In the picture, sprites, tiles and plain textures have the Color, and nothing lies beside them") {
        if (!DrawnPicture::CanDraw())
            return;

        for (const std::string kind : { "sprite", "tile", "texture" }) {
            CAPTURE(kind);
            DrawnPicture picture(16, 8, [&] {
                Ref<TextureAsset> white = CreateRef<TextureAsset>();
                white->SetFile({ 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 32, 0x28, 255, 255, 255, 255 });

                Ref<Flipbook> flipbook = CreateRef<Flipbook>();
                if (kind == "sprite")
                    flipbook->AddFrame(Sprite::Create(white));
                else if (kind == "tile")
                    flipbook->AddFrame(CreateRef<TileSet>(white, 1, 1), 0);
                else
                    flipbook->AddFrame(white->GetTexture());

                Screen screen;
                Picture& shown = screen.Add<Picture>(flipbook);
                shown.Color = Vec4f(1.0f, 0.0f, 0.0f, 1.0f);
                shown.Width = 16.0f;
                shown.Height = 8.0f;

                screen.Update(0.0f);
                screen.LayOut({ 16.0f, 8.0f });
                screen.Draw(1.0f);
            });

            CHECK(picture.GetColor(1, 4) == Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
            CHECK(picture.GetColor(5, 1) == Vec4f(1.0f, 0.0f, 0.0f, 1.0f));
            CHECK(picture.GetColor(10, 6) == Vec4f(1.0f, 0.0f, 0.0f, 1.0f));
            CHECK(picture.GetColor(14, 4) == Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
        }
    }

    TEST_CASE("A flipbook that is imported again with fewer frames goes on, in its new size") {
        if (!DrawnPicture::CanDraw())
            return;

        DrawnPicture(8, 8, [] {
            TempFolder folder;
            for (const char* name : { "0.png", "1.png", "2.png" })
                REQUIRE(SaveFile(folder / name, "P6 2 1 255\n" + std::string(6, '#')));

            Ref<Flipbook> flipbook = CreateRef<Flipbook>();
            REQUIRE(flipbook->Import(folder.Path()));

            Page page;
            Shown& picture = page.Window.Add<Shown>(flipbook);
            picture.FramesPerSecond = 1.0f;
            page.RunFrame();
            page.RunFrame(2.0f);
            CHECK(picture.GetShownSprite() == flipbook->GetSprite(2));
            CHECK(picture.GetBox().GetSize() == Vec2f(2.0f, 1.0f));

            for (const char* name : { "1.png", "2.png" })
                std::filesystem::remove(folder / name);
            REQUIRE(SaveFile(folder / "0.png", "P6 1 3 255\n" + std::string(9, '#')));
            REQUIRE(flipbook->Import(folder.Path()));
            CHECK(picture.GetShownSprite() == flipbook->GetSprite(0));

            page.RunFrame();
            page.Window.Draw(1.0f);
            CHECK(picture.GetShownSprite() == flipbook->GetSprite(0));
            CHECK(picture.GetBox().GetSize() == Vec2f(1.0f, 3.0f));
        });
    }

    TEST_CASE("A tile that isn't there is an error once, and not in every frame") {
        if (!DrawnPicture::CanDraw())
            return;

        DrawnPicture(8, 8, [] {
            Ref<TextureAsset> white = CreateRef<TextureAsset>();
            white->SetFile({ 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 32, 0x28, 255, 255, 255, 255 });

            const Ref<TileSet> tiles = CreateRef<TileSet>(white, 1, 1);
            Ref<Flipbook> flipbook = CreateRef<Flipbook>();
            flipbook->AddFrame(tiles, 0, 100);
            flipbook->AddFrame(tiles, 7);

            ErrorLog errors;
            Page page;
            page.Window.Add<Shown>(flipbook);
            for (int frame = 0; frame < 4; frame++) {
                page.RunFrame();
                page.Window.Draw(1.0f);
            }
            CHECK(errors.Errors.size() == 1);
        });
    }
#endif

    TEST_CASE("Without a sprite it takes no room") {
        Page page;
        CHECK(page.FindSize(page.Window.Add<Shown>()) == Vec2f());
        CHECK(page.FindSize(page.Window.Add<Shown>(CreateRef<Flipbook>())) == Vec2f());
    }
}
