#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/FontAsset.h>
#include <Core/EngineAssets.h>
#include <Graphics/TextLayout.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    std::vector<uint8_t> Roboto() {
        std::vector<uint8_t> file;
        REQUIRE(LoadFile(std::filesystem::u8path(EngineAssets::Path("fonts/Roboto-Medium.ttf")), file));
        return file;
    }

    std::vector<uint8_t> SavedFont(const FontAsset& font) {
        std::vector<BinaryAssetChunk> chunks;
        font.SerializeChunks(chunks);
        REQUIRE(chunks.size() == 1);
        return chunks[0].Data;
    }
}

TEST_SUITE("FontAsset") {
    TEST_CASE("Only fonts are fonts") {
        CHECK(Font::IsFont(Roboto()));

        CHECK_FALSE(Font::IsFont({}));
        CHECK_FALSE(Font::IsFont({ 0, 1, 0, 0 }));
        CHECK_FALSE(Font::IsFont(std::vector<uint8_t>(200, 'a')));
    }

    TEST_CASE("An imported font no longer needs its source") {
        TempFolder folder;
        AssetTypes::Register<FontAsset>();
        std::filesystem::copy(std::filesystem::u8path(EngineAssets::Path("fonts/Roboto-Medium.ttf")), folder / "body.ttf");

        FontAsset font;
        REQUIRE(font.Import(folder / "body.ttf"));
        REQUIRE(AssetFile::Save(font, folder / "Body.thebble"));
        std::filesystem::remove(folder / "body.ttf");

        Ref<FontAsset> loaded = AssetFile::Load<FontAsset>(folder / "Body.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetID() == font.GetID());
        CHECK(SavedFont(*loaded) == Roboto());
    }

    TEST_CASE("An asset and its font share one file in memory, until another one is imported") {
        FontAsset asset;
        asset.SetFile(Roboto());
        Ref<const std::vector<uint8_t>> file = asset.GetSharedFile();
        long owners = file.use_count();

        Ref<Font> font = asset.GetFont();
        CHECK(font != Font::GetDefault());
        CHECK(file.use_count() == owners + 1);

        asset.SetFile(Roboto());
        CHECK(asset.GetSharedFile() != file);
        CHECK(font->GetOwnGlyph('a'));
    }

    TEST_CASE("A bad font changes nothing") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "notes.txt", "These are notes, not a font"));

        FontAsset font;
        REQUIRE(font.Import(std::filesystem::u8path(EngineAssets::Path("fonts/Roboto-Medium.ttf"))));
        GUID id = font.GetID();

        CHECK_FALSE(font.Import(folder / "notes.txt"));
        CHECK_FALSE(font.Import(folder / "missing.ttf"));
        CHECK(font.GetID() == id);
        CHECK(SavedFont(font) == Roboto());
    }

    TEST_CASE("A font asset with a broken file isn't loaded, and the error names the file") {
        TempFolder folder;
        AssetTypes::Register<FontAsset>();
        FontAsset font;
        font.SetFile(std::vector<uint8_t>(200, 'a'));
        REQUIRE(AssetFile::Save(font, folder / "Broken.thebble"));

        ErrorLog log;
        CHECK_FALSE(AssetFile::Load<FontAsset>(folder / "Broken.thebble"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Broken.thebble") != std::string::npos);
    }

    struct FontsOfAGame {
        TempFolder Folder;
        Ref<Font> Body = Font::Create(FindFile("ProggyClean.ttf"));

        Thane::GUID Latin;
        Thane::GUID Cyrillic;
        Thane::GUID Broken;

        FontsOfAGame() {
            AssetTypes::RegisterEngineTypes();
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
            Latin = SaveFont("Latin.thebble", ReadFile(FindFile("Karla-Regular.ttf")));
            Cyrillic = SaveFont("Cyrillic.thebble", ReadFile(FindFile("DroidSans.ttf")));
            Broken = SaveFont("Broken.thebble", std::vector<uint8_t>(200, 'a'));

            REQUIRE(Body);
            REQUIRE_FALSE(Body->GetOwnGlyph(U'—'));
            REQUIRE_FALSE(Body->GetOwnGlyph(U'Ж'));
            REQUIRE_FALSE(OpenFont(Latin)->GetOwnGlyph(U'Ж'));
        }

        ~FontsOfAGame() {
            Font::UseFallbacks({});
            AssetManager::Open(Folder / "missing", "raw");
        }

        static std::string FindFile(const std::string& name) { return EngineAssets::Path("../ext/imgui/misc/fonts/" + name); }

        static std::vector<uint8_t> ReadFile(const std::string& path) {
            std::vector<uint8_t> file;
            REQUIRE(LoadFile(std::filesystem::u8path(path), file));
            return file;
        }

        static Thane::GUID SaveFont(const std::string& path, const std::vector<uint8_t>& file) {
            Ref<FontAsset> font = CreateRef<FontAsset>();
            font->SetFile(file);
            REQUIRE(AssetManager::Save(font, path));
            return font->GetID();
        }

        static Ref<Font> OpenFont(const Thane::GUID& id) { return AssetManager::Load<FontAsset>(id)->GetFont(); }

        const Font* FindOwner(char32_t letter) const { return Body->GetGlyphOrBox(letter)->Owner; }
    };

    TEST_CASE("The project's fallback fonts are asked in their order, before the engine's font") {
        FontsOfAGame game;
        CHECK(game.Body->GetGlyphOrBox(U'Ж') == Font::GetDefault()->GetOwnGlyph(U'Ж'));

        Font::UseFallbacks({ game.Latin, game.Cyrillic });
        CHECK(game.Body->GetGlyphOrBox(U'a') == game.Body->GetOwnGlyph(U'a'));
        CHECK(game.FindOwner(U'—') == FontsOfAGame::OpenFont(game.Latin).get());
        CHECK(game.Body->GetGlyphOrBox(U'Ж') == FontsOfAGame::OpenFont(game.Cyrillic)->GetOwnGlyph(U'Ж'));
        CHECK(game.FindOwner(U'語') == Font::GetDefault().get());

        Font::UseFallbacks({ game.Cyrillic, game.Latin });
        CHECK(game.FindOwner(U'—') == FontsOfAGame::OpenFont(game.Cyrillic).get());

        Font::UseFallbacks({});
        CHECK(game.FindOwner(U'Ж') == Font::GetDefault().get());
    }

    TEST_CASE("A fallback font is loaded when a letter needs it, and stays loaded") {
        FontsOfAGame game;
        ErrorLog log;
        Font::UseFallbacks({ game.Cyrillic, Thane::GUID::Generate() });

        const Glyph* glyph = game.Body->GetGlyphOrBox(U'Ж');
        CHECK(game.Body->GetGlyphOrBox(U'Ж') == glyph);
        CHECK(log.Errors.empty());

        game.Body->GetGlyphOrBox(U'語');
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A fallback font that is missing or broken is reported once, and the next one is asked") {
        FontsOfAGame game;

        for (const Thane::GUID& wrong : { Thane::GUID::Generate(), game.Broken }) {
            ErrorLog log;
            Font::UseFallbacks({ wrong, game.Cyrillic });

            for (char32_t letter : { U'Ж', U'я' })
                CHECK(game.FindOwner(letter) == FontsOfAGame::OpenFont(game.Cyrillic).get());

            CHECK(log.Errors.size() == 1);
        }
    }

    TEST_CASE("A finished layout keeps the fonts of its letters, also a fallback that is replaced") {
        FontsOfAGame game;
        Font::UseFallbacks({ game.Cyrillic });
        std::optional<TextLayout> layout = LayoutText("aЖaЖ", *game.Body, {});
        CHECK(layout->Fonts.size() == 2);

        Ref<FontAsset> fallback = AssetManager::Load<FontAsset>(game.Cyrillic);
        std::weak_ptr<Font> before = fallback->GetFont();
        fallback->SetFile(FontsOfAGame::ReadFile(FontsOfAGame::FindFile("Karla-Regular.ttf")));
        CHECK(layout->Glyphs[1].Glyph->Owner == before.lock().get());

        layout.reset();
        CHECK(before.expired());
    }

    TEST_CASE("A byte that isn't UTF-8 loads no fallback font") {
        FontsOfAGame game;
        ErrorLog log;
        Font::UseFallbacks({ Thane::GUID::Generate() });

        CHECK(LayoutText("Stra\xdf" "e", *game.Body, {}).Glyphs.size() == 6);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("UTF-8") != std::string::npos);
    }
}
