#include <doctest/doctest.h>

#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Animation/Flipbook.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetHandle.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Core/ThaneCommon.h>
#include <Physics/CollisionTags.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    const std::string s_Red  = "P6 1 1 255\n" + std::string("\xff\0\0", 3);
    const std::string s_Blue = "P6 1 1 255\n" + std::string("\0\0\xff", 3);
    const std::string s_Wide = "P6 2 1 255\n" + std::string("\0\0\xff\0\0\xff", 6);

    Str( Blade     );
    Str( Feet      );
    Str( Head      );
    Str( Colliders );

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Flipbook>();
            AssetTypes::Register<Sprite>();
            AssetTypes::Register<TileSet>();

            Write("walk/1.png", s_Blue);
            Write("walk/0.png", s_Red);
            Write("walk/notes.txt", "not a picture");
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        fs::path Raw(const std::string& path) { return Folder / ("raw/" + path); }
        void Write(const std::string& path, const std::string& text) { REQUIRE(SaveFile(Raw(path), text)); }
        void Start() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };

    std::string PictureNames(const Flipbook& book) {
        std::string names;
        for (uint32_t i = 0; i < book.GetFrameCount(); i++)
            names += book.GetFrame(i).Picture.Name + " ";

        return names;
    }

    Collider2D Dot(const char* name, float x) { return { CollisionShape2D::Circle({ x, 0.0f }, 1.0f), CollisionTags::Body, name }; }

    std::string ShapesOn(const Flipbook& book, uint32_t frame) {
        std::string shapes;
        for (const Collider2D& collider : book.GetSprite(frame)->GetColliders())
            shapes += collider.Name + " " + std::to_string((int)collider.Shape.Points[0].X) + " ";

        return shapes;
    }

    std::string SavedWithoutShapes(const Sprite& sprite) {
        YAML::Node data;
        sprite.Serialize(data);
        data.remove(Str::Colliders);

        return YAML::Dump(data);
    }
}

TEST_SUITE("Flipbook") {
    TEST_CASE("A folder of pictures becomes frames in name order") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();

        Ref<Flipbook> book = walk.Load();
        CHECK(PictureNames(*book) == "0.png 1.png ");
        CHECK(book->GetFrame(1).Picture.File == std::vector<uint8_t>(s_Blue.begin(), s_Blue.end()));
    }

    TEST_CASE("The numbers in the names count by their size, and .PNG is a picture too") {
        Project project;
        for (const char* name : { "run/run_1.png", "run/run_10.PNG", "run/run_2.png", "run/run_12.png" })
            project.Write(name, s_Red);

        Flipbook book;
        REQUIRE(book.Import(project.Raw("run")));
        CHECK(PictureNames(book) == "run_1.png run_2.png run_10.PNG run_12.png ");
    }

    TEST_CASE("Changes in the folder are imported at the next start") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();
        GUID id = walk.Load()->GetID();

        SUBCASE("Added") {
            project.Write("walk/2.png", s_Red);
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "0.png 1.png 2.png ");
        }
        SUBCASE("Removed") {
            fs::remove(project.Raw("walk/0.png"));
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "1.png ");
        }
        SUBCASE("Renamed") {
            fs::rename(project.Raw("walk/0.png"), project.Raw("walk/2.png"));
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "1.png 2.png ");
        }
        SUBCASE("Edited") {
            project.Write("walk/0.png", s_Blue + "#");
            project.Start();
            CHECK(walk.Load()->GetFrame(0).Picture.File.size() == s_Blue.size() + 1);
        }

        CHECK(walk.Load()->GetID() == id);
    }

    TEST_CASE("Importing again keeps how long each picture is held") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));
        book.SetHoldTicks(1, 3);

        project.Write("walk/00.png", s_Red);
        REQUIRE(book.Import(project.Raw("walk")));
        CHECK(PictureNames(book) == "0.png 00.png 1.png ");
        CHECK(book.GetFrame(2).HoldTicks == 3);
        CHECK(book.GetTickCount() == 5);
    }

    TEST_CASE("Pictures stand on the flipbook's pivot, also after importing again") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();

        {
            Ref<Flipbook> book = walk.Load();
            CHECK(book->GetSprite(0)->GetPixelsPerUnit() == Sprite::DefaultPixelsPerUnit);

            book->SetPivot({ 3.0f, 2.0f });
            book->SetPixelsPerUnit(16.0f);
            CHECK(book->GetSprite(0)->GetPivot() == Vec2f(3.0f, 2.0f));
            REQUIRE(AssetManager::Save(book, "Walk.thebble"));
        }

        project.Write("walk/2.png", s_Red);
        project.Start();

        Ref<Flipbook> loaded = walk.Load();
        REQUIRE(loaded->GetFrameCount() == 3);
        CHECK(loaded->GetSprite(2)->GetPivot() == Vec2f(3.0f, 2.0f));
        CHECK(loaded->GetSprite(2)->GetPixelsPerUnit() == 16.0f);
    }

    TEST_CASE("A folder that can't be used changes nothing") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));

        fs::create_directories(project.Raw("empty"));
        CHECK_FALSE(book.Import(project.Raw("empty")));
        CHECK_FALSE(book.Import(project.Raw("missing")));

        project.Write("walk/2.png", "half saved");
        CHECK_FALSE(book.Import(project.Raw("walk")));
        CHECK(book.GetFrameCount() == 2);
    }

    TEST_CASE("Frames from sprites and tile sets are saved as links") {
        Project project;
        project.Start();

        Ref<Sprite> sprite = CreateRef<Sprite>();
        Ref<TileSet> tiles = CreateRef<TileSet>();

        Flipbook book;
        book.AddFrame(sprite, 2);
        book.AddFrame(tiles, 7);
        REQUIRE(AssetFile::Save(book, project.Folder / "Book.thebble"));

        Ref<Flipbook> loaded = AssetFile::Load<Flipbook>(project.Folder / "Book.thebble");
        REQUIRE(loaded);
        REQUIRE(loaded->GetFrameCount() == 2);
        CHECK(loaded->GetFrame(0).Sprite.GetID() == sprite->GetID());
        CHECK(loaded->GetFrame(0).HoldTicks == 2);
        CHECK(loaded->GetFrame(1).Tiles.GetID() == tiles->GetID());
        CHECK(loaded->GetFrame(1).Tile == 7);
    }

    TEST_CASE("Shapes for one frame and for all come back from the file") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));
        book.AddCollider(1, Dot(Str::Blade, 7.0f));
        book.AddColliderToAll(Dot(Str::Feet, 1.0f));
        REQUIRE(AssetFile::Save(book, project.Folder / "Book.thebble"));

        Ref<Flipbook> loaded = AssetFile::Load<Flipbook>(project.Folder / "Book.thebble");
        REQUIRE(loaded);
        for (const Flipbook* shown : { (const Flipbook*)&book, (const Flipbook*)loaded.get() }) {
            CHECK(ShapesOn(*shown, 0) == "Feet 1 ");
            CHECK(ShapesOn(*shown, 1) == "Blade 7 Feet 1 ");
        }
    }

    TEST_CASE("A frame's own shape takes the place of one for all with its name") {
        Flipbook book;
        book.AddFrame(CreateRef<Sprite>());
        book.AddFrame(CreateRef<Sprite>());

        CHECK(ShapesOn(book, 0) == "");
        book.AddColliderToAll(Dot(Str::Feet, 1.0f));
        book.AddCollider(0, Dot(Str::Feet, 2.0f));
        CHECK(ShapesOn(book, 0) == "Feet 2 ");
        CHECK(ShapesOn(book, 1) == "Feet 1 ");
    }

    TEST_CASE("Two unnamed shapes with different tags both stay") {
        Flipbook book;
        book.AddFrame(CreateRef<Sprite>());
        book.AddColliderToAll({ CollisionShape2D::Circle({ 1.0f, 0.0f }, 1.0f), CollisionTags::Body });
        book.AddCollider(0, { CollisionShape2D::Circle({ 2.0f, 0.0f }, 1.0f), CollisionTags::Trigger });

        CHECK(ShapesOn(book, 0) == "Collider 2 Collider 1 ");
    }

    TEST_CASE("The shapes of a sprite count too, and the sprite itself stays as it was") {
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->AddCollider(Dot(Str::Feet, 5.0f));
        sprite->AddCollider(Dot(Str::Blade, 6.0f));

        Flipbook book;
        book.AddFrame(sprite);
        CHECK(book.GetSprite(0) == sprite);

        book.AddCollider(0, Dot(Str::Blade, 7.0f));
        book.AddColliderToAll(Dot(Str::Feet, 1.0f));
        CHECK(ShapesOn(book, 0) == "Blade 7 Feet 5 ");
        CHECK(sprite->GetColliders()[1].Shape.Points[0].X == 6.0f);

        sprite->ClearColliders();
        CHECK(ShapesOn(book, 0) == "Blade 7 Feet 1 ");
    }

    TEST_CASE("Shapes of a frame and those for all are cleared on their own, and those of the sprite stay") {
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->AddCollider(Dot(Str::Head, 5.0f));

        Flipbook book;
        book.AddFrame(sprite);
        book.AddFrame(sprite);
        book.AddCollider(0, Dot(Str::Blade, 6.0f));
        book.AddCollider(1, Dot(Str::Blade, 7.0f));
        book.AddColliderToAll(Dot(Str::Feet, 1.0f));
        CHECK(ShapesOn(book, 0) == "Blade 6 Head 5 Feet 1 ");

        const uint32_t version = book.GetVersion();
        book.ClearColliders(0);
        CHECK(book.GetVersion() == version + 1);
        CHECK(ShapesOn(book, 0) == "Head 5 Feet 1 ");
        CHECK(ShapesOn(book, 1) == "Blade 7 Head 5 Feet 1 ");

        book.ClearCollidersOfAll();
        CHECK(book.GetVersion() == version + 2);
        CHECK(ShapesOn(book, 0) == "Head 5 ");
        CHECK(ShapesOn(book, 1) == "Blade 7 Head 5 ");
        CHECK(book.GetSprite(0) == sprite);

        ErrorLog errors;
        book.ClearColliders(2);
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("frame 2 has no shapes to clear") != std::string::npos);
    }

    TEST_CASE("A frame with shapes shows its sprite as it is, also after a change") {
        Ref<Sprite> sprite = Sprite::Create(CreateRef<TextureAsset>(), Recti { 0, 0, 32, 64 });
        Flipbook book;
        book.AddFrame(sprite);
        book.AddCollider(0, Dot(Str::Blade, 7.0f));
        CHECK(book.GetSprite(0) == book.GetSprite(0));
        CHECK(SavedWithoutShapes(*book.GetSprite(0)) == SavedWithoutShapes(*sprite));

        sprite->SetPivot({ 3.0f, 2.0f });
        CHECK(book.GetSprite(0)->GetPivot() == Vec2f(3.0f, 2.0f));
        sprite->SetPixelsPerUnit(16.0f);
        CHECK(book.GetSprite(0)->GetPixelsPerUnit() == 16.0f);
        sprite->SetRegion(Recti { 0, 0, 16, 16 });
        CHECK(book.GetSprite(0)->GetRegion() == sprite->GetRegion());
        sprite->SetBorder({ 1, 2, 3, 4 });
        CHECK(book.GetSprite(0)->GetBorder() == sprite->GetBorder());

        CHECK(SavedWithoutShapes(*book.GetSprite(0)) == SavedWithoutShapes(*sprite));
        CHECK(ShapesOn(book, 0) == "Blade 7 ");
    }

    TEST_CASE("A frame that isn't there is an error with the number of frames") {
        Flipbook book;
        book.AddFrame(CreateRef<Sprite>());

        ErrorLog log;
        SUBCASE("For a shape") { book.AddCollider(1, Dot(Str::Blade, 1.0f)); }
        SUBCASE("To hold it longer") { book.SetHoldTicks(1, 4); }
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("has 1 frames") != std::string::npos);
        CHECK(ShapesOn(book, 0) == "");
        CHECK(book.GetTickCount() == 1);
    }

    TEST_CASE("Pictures without a size are refused") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));
        book.SetPixelsPerUnit(16.0f);

        ErrorLog log;
        for (float pixels : { 0.0f, -16.0f, NAN, INFINITY })
            book.SetPixelsPerUnit(pixels);
        CHECK(book.GetSprite(0)->GetPixelsPerUnit() == 16.0f);
        CHECK(log.Errors.size() == 4);
    }

    TEST_CASE("Importing again keeps the shapes, and says which were lost or may not fit") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));
        book.AddCollider(1, Dot(Str::Blade, 7.0f));
        WarningLog log;

        SUBCASE("The same picture, now later") {
            project.Write("walk/00.png", s_Red);
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(ShapesOn(book, 1) == "");
            CHECK(ShapesOn(book, 2) == "Blade 7 ");
            CHECK(log.Warnings.empty());
        }
        SUBCASE("Its picture is gone") {
            fs::remove(project.Raw("walk/1.png"));
            REQUIRE(book.Import(project.Raw("walk")));
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("without 1.png") != std::string::npos);
        }
        SUBCASE("A frame made from a sprite is gone") {
            book.AddFrame(CreateRef<Sprite>());
            book.AddCollider(2, Dot(Str::Blade, 5.0f));
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(book.GetFrameCount() == 2);
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("without frame 2,") != std::string::npos);
        }
        SUBCASE("A picture without shapes is gone") {
            fs::remove(project.Raw("walk/0.png"));
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(ShapesOn(book, 0) == "Blade 7 ");
            CHECK(log.Warnings.empty());
        }
        SUBCASE("Its picture has another size") {
            project.Write("walk/0.png", s_Wide);
            project.Write("walk/1.png", s_Wide);
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(ShapesOn(book, 1) == "Blade 7 ");
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("another size of 1.png.") != std::string::npos);
        }
        SUBCASE("All pictures have another size, and a shape is for all") {
            book.AddColliderToAll(Dot(Str::Feet, 1.0f));
            project.Write("walk/0.png", s_Wide);
            project.Write("walk/1.png", s_Wide);
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(ShapesOn(book, 0) == "Feet 1 ");
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("another size of 0.png, 1.png.") != std::string::npos);
        }
        SUBCASE("Its picture has other colors") {
            project.Write("walk/1.png", s_Red);
            REQUIRE(book.Import(project.Raw("walk")));
            CHECK(ShapesOn(book, 1) == "Blade 7 ");
            CHECK(log.Warnings.empty());
        }
    }
}
