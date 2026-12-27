#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/TextureAsset.h>
#include <Asset/TextureCubeAsset.h>
#include <Core/ThaneCommon.h>
#include <Graphics/Image.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Enlarged );

    const std::string s_RedAboveBlue = "P6 1 2 255\n" + std::string("\xff\0\0\0\0\xff", 6);
    const std::string s_Taller       = "P6 1 3 255\n" + std::string(9, '\x10');

    std::vector<uint8_t> SavedPicture(const TextureAsset& texture) {
        std::vector<BinaryAssetChunk> chunks;
        texture.SerializeChunks(chunks);
        REQUIRE(chunks.size() == 1);
        return chunks[0].Data;
    }
}

TEST_SUITE("TextureAsset") {
    TEST_CASE("Pictures decode to RGBA with the bottom row first") {
        Image image = Image::Decode({ s_RedAboveBlue.begin(), s_RedAboveBlue.end() });
        REQUIRE(image.Loaded);
        CHECK(image.Width == 1);
        CHECK(image.Height == 2);
        CHECK(image.Pixels == std::vector<uint8_t> { 0, 0, 255, 255, 255, 0, 0, 255 });

        CHECK_FALSE(Image::Decode({}).Loaded);
    }

    TEST_CASE("Half the size averages colors, and transparent pixels don't darken them") {
        std::vector<uint8_t> row = { 100, 0, 0, 255, 200, 0, 0, 255, 250, 0, 0, 255, 0, 0, 0, 0 };
        Image image { 4, 2, row, true };
        image.Pixels.insert(image.Pixels.end(), row.begin(), row.end());

        Image half = image.ShrinkToHalf();
        CHECK(half.Width == 2);
        CHECK(half.Height == 1);
        CHECK(half.Pixels == std::vector<uint8_t> { 150, 0, 0, 255, 250, 0, 0, 128 });

        Image quarter = half.ShrinkToHalf();
        CHECK(quarter.Width == 1);
        CHECK(quarter.Height == 1);
        CHECK(quarter.ShrinkToHalf().Pixels == quarter.Pixels);

        Image clearWhite { 2, 2, { 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0 }, true };
        CHECK(clearWhite.ShrinkToHalf().Pixels == std::vector<uint8_t> { 255, 255, 255, 0 });
    }

    TEST_CASE("Transparent pixels take the color of the visible ones around them") {
        Image image { 4, 2, {
            255, 255, 255, 255,   0,   0,   0,   0,   0,   0,   0,   0,   9,   9,   9,   0,
            255, 255, 255, 255,   0,   0,   0,   0, 200, 100,   0,  85,   9,   9,   9,   0
        }, true };
        image.ColorTransparentPixels();

        CHECK(image.Pixels == std::vector<uint8_t> {
            255, 255, 255, 255, 247, 233, 219,   0, 200, 100,   0,   0, 200, 100,   0,   0,
            255, 255, 255, 255, 247, 233, 219,   0, 200, 100,   0,  85, 200, 100,   0,   0
        });

        Image clear { 1, 1, { 9, 9, 9, 0 }, true };
        clear.ColorTransparentPixels();
        CHECK(clear.Pixels == std::vector<uint8_t> { 9, 9, 9, 0 });
    }

    TEST_CASE("An imported picture no longer needs its source") {
        TempFolder folder;
        AssetTypes::Register<TextureAsset>();
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));

        TextureAsset texture;
        REQUIRE(texture.Import(folder / "tree.ppm"));
        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        std::filesystem::remove(folder / "tree.ppm");

        Ref<TextureAsset> loaded = AssetFile::Load<TextureAsset>(folder / "Tree.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetID() == texture.GetID());
        CHECK(SavedPicture(*loaded) == std::vector<uint8_t>(s_RedAboveBlue.begin(), s_RedAboveBlue.end()));
    }

    TEST_CASE("Importing again keeps the ID, and a bad picture changes nothing") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));
        REQUIRE(SaveFile(folder / "taller.ppm", s_Taller));
        REQUIRE(SaveFile(folder / "notes.txt", "not a picture"));

        TextureAsset texture;
        REQUIRE(texture.Import(folder / "tree.ppm"));
        GUID id = texture.GetID();

        REQUIRE(texture.Import(folder / "taller.ppm"));
        CHECK(texture.GetID() == id);

        AssetTypes::Register<TextureAsset>();
        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        REQUIRE(texture.Import(folder / "taller.ppm"));
        CHECK_FALSE(texture.IsDirty());

        CHECK_FALSE(texture.Import(folder / "notes.txt"));
        CHECK_FALSE(texture.Import(folder / "missing.png"));
        CHECK(SavedPicture(texture) == std::vector<uint8_t>(s_Taller.begin(), s_Taller.end()));
    }

    TEST_CASE("A picture that is smooth when enlarged stays so") {
        TempFolder folder;
        AssetTypes::Register<TextureAsset>();
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));
        REQUIRE(SaveFile(folder / "taller.ppm", s_Taller));

        TextureAsset texture;
        REQUIRE(texture.Import(folder / "tree.ppm"));
        CHECK(texture.GetEnlarged() == Enlarged::Sharp);

        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        texture.SetEnlarged(Enlarged::Smooth);
        CHECK(texture.IsDirty());

        REQUIRE(texture.Import(folder / "taller.ppm"));
        CHECK(texture.GetEnlarged() == Enlarged::Smooth);

        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        Ref<TextureAsset> loaded = AssetFile::Load<TextureAsset>(folder / "Tree.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetEnlarged() == Enlarged::Smooth);
    }

    TEST_CASE("Only what differs from the usual is in the file of a texture") {
        YAML::Node data(YAML::NodeType::Map);
        TextureAsset texture;
        texture.Serialize(data);
        CHECK(data.size() == 0);

        TextureAsset loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetEnlarged() == Enlarged::Sharp);

        texture.SetEnlarged(Enlarged::Smooth);
        texture.Serialize(data);
        CHECK(data[Str::Enlarged].Scalar() == "Smooth");
    }

    TEST_CASE("A word that is neither sharp nor smooth is reported, and the picture still loads") {
        WarningLog log;
        YAML::Node data;
        data[Str::Enlarged] = "Smoth";

        TextureAsset texture;
        REQUIRE(texture.Deserialize(data, 1));
        CHECK(texture.GetEnlarged() == Enlarged::Sharp);
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Smoth") != std::string::npos);
    }
}

TEST_SUITE("TextureCubeAsset") {
    TEST_CASE("Each face comes from its place in the cross") {
        Image cross { 8, 6, std::vector<uint8_t>(8 * 6 * 4), true };
        for (uint32_t row = 0; row < 6; row++) {
            for (uint32_t column = 0; column < 8; column++) {
                uint8_t* pixel = &cross.Pixels[((5 - row) * 8 + column) * 4];
                pixel[0] = (uint8_t)column;
                pixel[1] = (uint8_t)row;
            }
        }

        const uint8_t corners[6][2] = { { 4, 2 }, { 0, 2 }, { 2, 0 }, { 2, 4 }, { 2, 2 }, { 6, 2 } };
        for (uint32_t face = 0; face < 6; face++) {
            std::vector<uint8_t> pixels = TextureCube::CutFace(cross, face);
            REQUIRE(pixels.size() == 2 * 2 * 4);
            CHECK(pixels[0] == corners[face][0]);
            CHECK(pixels[1] == corners[face][1]);
            CHECK(pixels[12] == corners[face][0] + 1);
            CHECK(pixels[13] == corners[face][1] + 1);
        }
    }

    TEST_CASE("Only a picture 4 faces wide and 3 high can be imported") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "sky.ppm", "P6 4 3 255\n" + std::string(36, '\x10')));
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));

        CHECK(TextureCubeAsset().Import(folder / "sky.ppm"));
        CHECK_FALSE(TextureCubeAsset().Import(folder / "tree.ppm"));
    }
}
