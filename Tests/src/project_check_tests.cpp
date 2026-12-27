#include <doctest/doctest.h>

#include <algorithm>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/BinaryAssetFile.h>
#include <Asset/FontAsset.h>
#include <Asset/TextureAsset.h>
#include <Core/EngineAssets.h>
#include <ProjectCheck.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    constexpr char s_TreeID[]    = "11111111-1111-4111-8111-111111111111";
    constexpr char s_ShaderID[]  = "22222222-2222-4222-8222-222222222222";
    constexpr char s_MissingID[] = "33333333-3333-4333-8333-333333333333";
    constexpr char s_SceneID[]   = "44444444-4444-4444-8444-444444444444";

    constexpr char s_PlainSprite[] = "  PixelsPerUnit: 32\n  Texture: ~\n";

    std::string MakePicture(int size) {
        const std::string side = std::to_string(size);
        return "P6 " + side + " " + side + " 255\n" + std::string(size * size * 3, '\x7f');
    }

    bool ContainsText(const std::vector<std::string>& lines, const std::string& text) {
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
    }

    struct Camp {
        Camp() {
            AssetTypes::RegisterEngineTypes();

            Settings.Name = "Camp";
            Settings.Folder = Folder.Path();
            Settings.RawFolder = "raw";
        }

        static std::string MakeText(const std::string& name, const std::string& type, const std::string& id, const std::string& data, int version = 1) {
            return "Thebble: 1\nType: " + type + "\nId: " + id + "\nCodeName: " + name + "\nTypeVersion: " + std::to_string(version) + "\nData:\n" + data;
        }

        void Add(const std::string& name, const std::string& type, const std::string& id, const std::string& data, int version = 1) {
            REQUIRE(SaveFile(Folder / ("assets/" + name), MakeText(name, type, id, data, version)));
        }

        void AddTown(const std::vector<std::string>& components) {
            std::string entities = "  Entities:\n";
            for (const std::string& component : components)
                entities += "    - Components:\n        " + component + "\n";

            Add("Town.thicket", "Scene", s_ShaderID, entities);
        }

        void AddTexture(const std::string& data, const std::string& picture) {
            const std::string text = MakeText("Icons.thebble", "Texture", s_TreeID, data);
            REQUIRE(SaveFile(Folder / "assets/Icons.thebble", BinaryAssetFile::Write(text, { { "File", { picture.begin(), picture.end() } } })));
        }

        void AddStartScene() {
            Add("Start.thicket", "Scene", s_SceneID, "  Entities: []\n");
            Settings.StartScene = Thane::GUID::FromString(s_SceneID);
        }

        void AddWind(const std::string& values) {
            Add("Wind.thebble", "Shader", s_ShaderID, "  Source: Wind\n  .metal:\n    CodeHash: a\n    Parameters:\n      Speed: Float\n");
            Add("Sway.thebble", "Material", s_TreeID, std::string("  Shader: ") + s_ShaderID + "\n" + values);
        }

        std::string AddSheet(int size = 2) {
            TextureAsset sheet;
            REQUIRE(SaveFile(Folder / "keys.ppm", MakePicture(size)));
            REQUIRE(sheet.Import(Folder / "keys.ppm"));
            REQUIRE(AssetFile::Save(sheet, Folder / "assets/Sheet.thebble"));

            return sheet.GetID().ToString();
        }

        void AddKeys(const std::string& cellSize, const std::string& cells) {
            Add("Keys.thebble", "PromptSet", s_TreeID, "  Texture: " + AddSheet() + "\n  CellSize: " + cellSize + "\n  Cells: " + cells + "\n");
        }

        size_t Check() const { return CountProblems(Settings); }

        size_t CountWarnings() const {
            size_t warnings = 0;
            uint32_t sink = Log::AddSink([&](LogLevel level, const char* text) { warnings += level == LogLevel::Warning; }, false);
            Check();
            Log::RemoveSink(sink);

            return warnings;
        }

        bool HasError(const std::string& text) const {
            ErrorLog log;
            Check();

            return ContainsText(log.Errors, text);
        }

        bool HasWarning(const std::string& text) const {
            WarningLog log;
            Check();

            return ContainsText(log.Warnings, text);
        }

        TempFolder Folder;
        ProjectSettings Settings;
    };
}

TEST_SUITE("ProjectCheck") {
    TEST_CASE("A new project has no problems, and checking it writes nothing") {
        Camp camp;
        CHECK(camp.Check() == 0);
        CHECK(camp.Folder.FileCount() == 0);
    }

    TEST_CASE("A link to a missing asset is a problem") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_TreeID, std::string("  PixelsPerUnit: 32\n  Texture: ") + s_MissingID + "\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The ID of an entity in a scene isn't a link") {
        Camp camp;
        camp.Add("Town.thicket", "Scene", s_TreeID, std::string("  Entities:\n    - Name: Well\n      Id: ") + s_MissingID + "\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("Copies, repeated names, loose files and broken files are problems") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_TreeID, s_PlainSprite);
        CHECK(camp.Check() == 0);

        std::filesystem::copy_file(camp.Folder / "assets/Tree.thebble", camp.Folder / "assets/Tree copy.thebble");
        CHECK(camp.Check() == 1);
        std::filesystem::remove(camp.Folder / "assets/Tree copy.thebble");

        REQUIRE(SaveFile(camp.Folder / "assets/tree.png", "tree"));
        CHECK(camp.Check() == 1);
        std::filesystem::remove(camp.Folder / "assets/tree.png");

        REQUIRE(SaveFile(camp.Folder / "assets/Broken.thebble", "just words"));
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The project's icon and start scene have to exist") {
        Camp camp;
        camp.Settings.Icon = Thane::GUID::FromString(s_TreeID);
        camp.Settings.StartScene = Thane::GUID::FromString(s_MissingID);
        CHECK(camp.Check() == 2);

        camp.Add("Tree.thebble", "Sprite", s_TreeID, s_PlainSprite);
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A scene has at most one default entry point") {
        const std::string point = "{Name: Door, Components: {EntryPoint: {IsDefault: true}}}";
        const std::string other = "{Name: Gate, Components: {EntryPoint: {IsDefault: false}}}";

        Camp camp;
        camp.Add("Town.thicket", "Scene", s_TreeID, "  Entities: [" + point + ", " + other + ", {Name: Tree}]\n");
        CHECK(camp.Check() == 0);

        camp.Add("Town.thicket", "Scene", s_TreeID, "  Entities: [" + point + ", {Name: Wall, Components: ~, Children: [" + point + "]}]\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("Two scenes can't have one name") {
        Camp camp;
        camp.Add("Town.thicket", "Scene", s_TreeID, "  Entities: []\n");
        REQUIRE(SaveFile(camp.Folder / "assets/Old.thicket", Camp::MakeText("Town.thicket", "Scene", s_ShaderID, "  Entities: []\n")));
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("are both a Scene with the code name Town.thicket"));
    }

    TEST_CASE("Keep and Forget name a component of the engine or of a scene, or there is a warning") {
        Camp camp;
        camp.AddTown({ "Persistent: { Name: Chest, Keep: [Transform, Purse, Trnsform] }", "Persistent: { Name: Door, Forget: [Padlok] }", "Purse: { Coins: 3 }" });
        CHECK(camp.Check() == 0);
        CHECK(camp.HasWarning("Town.thicket: Keep has Trnsform, and neither the engine nor a scene has such a component. That is fine if the game registers it. Did you mean Transform?"));
        CHECK(camp.HasWarning("Town.thicket: Forget has Padlok,"));
        CHECK_FALSE(camp.HasWarning("Keep has Purse"));
        CHECK_FALSE(camp.HasWarning("Keep has Transform"));

        const WarningLog warnings;
        camp.AddTown({ "Persistent: { Name: Chest, Keep: [Padlok] }", "Persistent: { Name: Box, Keep: [Padlok] }" });
        CountProblems(camp.Settings);
        CHECK(std::count_if(warnings.Warnings.begin(), warnings.Warnings.end(), [](const std::string& warning) { return warning.find("Padlok") != std::string::npos; }) == 1);

        camp.Add("Village.thicket", "Scene", s_SceneID, "  Entities:\n    - Components:\n        Persistent: { Name: Box, Keep: [Padlok] }\n");
        CountProblems(camp.Settings);
        CHECK(ContainsText(warnings.Warnings, "Village.thicket: Keep has Padlok,"));
    }

    TEST_CASE("The collision tags of shapes have to be in the project") {
        Camp camp;
        camp.Add("Pond.thebble", "Sprite", s_TreeID, std::string(s_PlainSprite) + "  Colliders:\n    - {Type: Circle, Tag: Water, Points: [[1, 1]], Radius: 1}\n    - {Type: Circle, Tag: Solid, Points: [[1, 1]], Radius: 1}\n");
        CHECK(camp.Check() == 1);

        camp.Settings.Collision.AddTag("Water");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("A material has to fit its shader") {
        Camp camp;
        camp.AddWind("  Values:\n    Speed: 1.5\n");
        CHECK(camp.Check() == 0);

        camp.AddWind("  Values:\n    Speed: fast\n");
        CHECK(camp.Check() == 1);

        camp.AddWind("  Values:\n    Speed: 1.5\n    Rain: 1\n");
        CHECK(camp.Check() == 1);

        camp.AddWind("  Textures:\n    u_Leaf: ~\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A fallback font has to be a font of the project, with a file that can be read") {
        Camp camp;
        FontAsset han;
        REQUIRE(han.Import(std::filesystem::u8path(EngineAssets::Path("fonts/Roboto-Medium.ttf"))));
        camp.Settings.FallbackFonts = { han.GetID() };
        CHECK(camp.Check() == 1);

        REQUIRE(AssetFile::Save(han, camp.Folder / "assets/Han.thebble"));
        CHECK(camp.Check() == 0);

        han.SetFile({ 'n', 'o', ' ', 'f', 'o', 'n', 't' });
        REQUIRE(AssetFile::Save(han, camp.Folder / "assets/Han.thebble"));
        CHECK(camp.Check() == 1);

        camp.Add("Han.thebble", "ActionSet", han.GetID().ToString(), "  Actions: []\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The style of the UI has to be a style of the project") {
        Camp camp;
        camp.Settings.UI.Style = AssetRef<UIStyle>::WithoutLoading(Thane::GUID::FromString(s_TreeID));
        CHECK(camp.Check() == 1);

        for (const char* looks : { "{}", "", "{ Button: { TextSize: 3 }, Label: }" }) {
            camp.Add("Dark.thebble", "UIStyle", s_TreeID, std::string("  Looks: ") + looks + "\n");
            CHECK(camp.Check() == 0);
        }

        for (const char* looks : { "[Button]", "5", "{ Button: 5, Label: { TextSize: 3 } }" }) {
            camp.Add("Dark.thebble", "UIStyle", s_TreeID, std::string("  Looks: ") + looks + "\n");
            CHECK(camp.Check() == 1);
        }

        camp.Add("Dark.thebble", "ActionSet", s_TreeID, "  Actions: []\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("Action sets have to exist, know their inputs and agree on the kind of an action") {
        Camp camp;
        camp.Settings.ActionSets = { Thane::GUID::FromString(s_TreeID) };
        CHECK(camp.Check() == 1);

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape]}\n");
        CHECK(camp.Check() == 0);

        camp.Add("Boat.thebble", "ActionSet", s_ShaderID, "  Actions:\n    - {Name: Anchor, Inputs: [Key.Spcae]}\n    - {Name: Pause, Kind: Axis}\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A prompt in a text has to be an action or an input") {
        Camp camp;
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Interact, Inputs: [Key.E, Pad.South]}\n");

        auto countWith = [&](const std::string& text, const std::string& isRich) {
            camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"" + text + "\", RichText: " + isRich + "}\n");
            return camp.Check();
        };

        CHECK(countWith("Press {Interact} or {Pad.South}, {{not this}", "true") == 0);
        CHECK(countWith("Press {Intract} or {Pad.Sout}", "true") == 2);
        CHECK(countWith("Press {Intract}", "false") == 0);

        camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"{Intract}\"}\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("A prompt is found in every form a text is saved in, but a value isn't one") {
        Camp camp;
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Interact, Inputs: [Key.E]}\n");
        camp.Add("Texts.thebble", "TextTable", s_SceneID, "  Texts:\n    Open: { en: Open }\n");

        const std::pair<std::string, size_t> texts[] = {
            { "{ID: Open, Text: \"Press {Interact} or {Intract}\"}", 1 },
            { "{Text: \"{Interact} {Lap} {Seconds:1} {Intract}\", Values: {Lap: 3, Seconds: 1.5}}", 1 },
            { "{Text: \"{ {Lap} {Interact} }\", Values: {Lap: 3}}", 0 },
            { "{Text: \"{Item}\", Values: {Item: {Text: \"{Intract} {Lap}\", Values: {Lap: 3}}}}", 1 },
            { "{Text: \"{Item}\", Values: {Item: \"{Intract}\"}}", 0 },
            { "{Text: \"{a {{b} {Interact}\", Values: {Lap: 3}}", 0 },
            { "\"{ {Interact} }\"", 0 },
            { "\"{ {Intract} }\"", 1 },
            { "{Text: \"{Interact:1}\", Values: {Lap: 3}}", 1 },
            { "{ID: Open}", 0 }
        };
        for (const auto& [text, problems] : texts) {
            CAPTURE(text);
            camp.AddTown({ "Text: {Text: " + text + ", RichText: true}" });
            CHECK(camp.Check() == problems);
        }
    }

    TEST_CASE("A misspelled value is compared with the values beside it") {
        Camp camp;
        camp.AddTown({ "Text: {Text: {Text: \"{Lapp:1}\", Values: {Lap: 3}}, RichText: true}" });
        CHECK(camp.Check() == 0);
        CHECK(camp.HasWarning("a text has {Lapp}, "));
        CHECK(camp.HasWarning("did you mean {Lap}?"));

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Interact, Inputs: [Key.E]}\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("a text has {Lapp}, "));
        CHECK(camp.HasError("Did you mean {Lap}?"));
    }

    TEST_CASE("Each broken text is a problem with its line, and what comes after it is still checked") {
        Camp camp;
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Interact, Inputs: [Key.E]}\n");

        const std::string broken = "{Text: Lap, Valeus: {Lap: 3}}";
        camp.AddTown({ "Text: {Text: " + broken + ", RichText: true}" });
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("Did you mean Values"));
        CHECK(camp.HasError("line 9"));

        const std::pair<std::vector<std::string>, size_t> towns[] = {
            { { "Text: {Text: " + broken + ", RichText: true}", "Text: {Text: \"{Intract}\", RichText: true}" }, 2 },
            { { "Text: {Text: " + broken + ", RichText: true}", "Text: {Text: " + broken + ", RichText: true}" }, 2 },
            { { "Text: {Text: " + broken + ", RichText: false}" }, 1 },
            { { "Text: {Text: " + broken + "}" }, 1 },
            { { "Text: {Text: \"{Intract}\", RichText: treu}" }, 1 },
            { { "Text: {Text: Lap, RichText: [true]}" }, 1 },
            { { "Sign: {Text: {Title: Inn}, RichText: true}" }, 0 }
        };
        for (const auto& [components, problems] : towns) {
            CAPTURE(components[0]);
            camp.AddTown(components);
            CHECK(camp.Check() == problems);
        }

        camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Children:\n        - Components:\n            Text: {Text: \"{Intract}\", RichText: true}\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("No start scene is a warning, because the game may set it in code") {
        Camp camp;
        CHECK(camp.Check() == 0);
        CHECK(camp.CountWarnings() == 1);

        camp.AddStartScene();
        CHECK(camp.CountWarnings() == 0);
    }

    TEST_CASE("A prompt is only a warning when the game may make its actions in code") {
        Camp camp;
        camp.AddStartScene();
        camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"{Interact}\", RichText: true}\n");
        CHECK(camp.Check() == 0);
        CHECK(camp.CountWarnings() == 1);
    }

    TEST_CASE("A broken scene is one problem, and doesn't end the check") {
        Camp camp;
        camp.AddStartScene();
        for (const char* data : { "  words\n", "  Entities: {a: b}\n", "  Entities:\n    - Children: {x: y}\n", "  Entities:\n    - Components: [Text]\n", "  Entities:\n    - Components: {[Text]: {}}\n",
                                   "  Entities: [words]\n", "  ClearColor: [1, a, 0, 1]\n", "  ClearColor: red\n" }) {
            CAPTURE(data);
            camp.Add("Town.thicket", "Scene", s_ShaderID, data);
            CHECK(camp.Check() == 1);
        }

        camp.Add("Town.thicket", "Scene", s_ShaderID, "  ClearColor:\n  Entities:\n    - Components:\n      Children:\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("The project's prompts have to exist, and name known inputs") {
        Camp camp;
        camp.Settings.Input.KeyboardPrompts = Thane::GUID::FromString(s_TreeID);
        camp.Settings.Input.GamepadPrompts[GamepadKind::Xbox] = Thane::GUID::FromString(s_MissingID);
        CHECK(camp.Check() == 2);

        camp.AddKeys("1", "{Key.E: [0, 0], Key.Spcae: [1, 0]}");
        CHECK(camp.Check() == 2);

        camp.Settings.Input.GamepadPrompts.clear();
        CHECK(camp.Check() == 1);

        camp.Add("Keys.thebble", "Sprite", s_TreeID, s_PlainSprite);
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("A set of prompts the game can't use is a problem") {
        Camp camp;
        camp.AddKeys("1", "{Key.E: [1, 1], Key.Space: [0, 0, 2]}");
        CHECK(camp.Check() == 0);

        for (const char* cells : { "{Key.E: [0]}", "{Key.E: [2, 0]}", "{Key.E: [1, 0, 2]}", "{Key.E: [0, 0, 0]}", "{Key.E: [a, 0]}", "{Key.E: left}", "[Key.E, Key.Q]", "~" }) {
            CAPTURE(cells);
            camp.AddKeys("1", cells);
            CHECK(camp.Check() == 1);
        }

        camp.AddKeys("0", "{Key.E: [0, 0]}");
        CHECK(camp.Check() == 1);

        for (const char* data : { "  CellSize: 1\n  Cells: {Key.E: [0, 0]}\n", "  words\n" }) {
            CAPTURE(data);
            camp.Add("Keys.thebble", "PromptSet", s_TreeID, data);
            CHECK(camp.Check() == 1);
        }

        camp.Add("Keys.thebble", "PromptSet", s_TreeID, "  Texture: " + camp.AddSheet() + "\n  CellSize: 1\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The asset folder has to be inside the project") {
        Camp camp;
        for (const char* folder : { "../assets", "", "/assets", ".assets" }) {
            CAPTURE(folder);
            camp.Settings.AssetFolder = folder;
            CHECK(camp.Check() == 1);
        }
    }

    TEST_CASE("The raw folder can't be inside the asset folder") {
        Camp camp;
        camp.Settings.RawFolder = "assets/raw";
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("A tileset the game can't read is a problem") {
        Camp camp;
        const std::string texture = "  Texture: " + camp.AddSheet() + "\n";
        for (const char* data : { "", "  TileSize: [0, 32]\n", "  TileSize: big\n", "  TileSize: [32, 32]\n  Tiles: [{Tags: [Water]}]\n", "  TileSize: [32, 32]\n  Tiles: [{Tile: -1}]\n" }) {
            CAPTURE(data);
            camp.Add("Meadow.thebble", "TileSet", s_TreeID, texture + data);
            CHECK(camp.Check() == 1);
        }

        const std::string tiles = "  TileSize: [32, 32]\n  Tiles: [{Tile: 3, Tags: [Water]}]\n";
        camp.Add("Meadow.thebble", "TileSet", s_TreeID, texture + tiles, 99);
        CHECK(camp.Check() == 1);

        camp.Add("Meadow.thebble", "TileSet", s_TreeID, texture + tiles);
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("A sprite the game can't read is a problem") {
        Camp camp;
        for (const char* data : { "  words\n", "  {}\n", "  Texture: ~\n", "  PixelsPerUnit: 32\n", "  PixelsPerUnit: 32\n  Texture: [1]\n", "  PixelsPerUnit: 0\n  Texture: ~\n", "  PixelsPerUnit: many\n  Texture: ~\n" }) {
            CAPTURE(data);
            camp.Add("Frame.thebble", "Sprite", s_TreeID, data);
            CHECK(camp.Check() == 1);
        }

        for (const char* data : { "  Region: [0, 0, -8, 8]\n", "  Border: {Bottom: -7}\n", "  Border: wide\n" }) {
            CAPTURE(data);
            camp.Add("Frame.thebble", "Sprite", s_TreeID, std::string(s_PlainSprite) + data);
            CHECK(camp.Check() == 1);
        }

        camp.Add("Frame.thebble", "Sprite", s_TreeID, s_PlainSprite, 99);
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The texture of a sprite has to be a texture") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_ShaderID, s_PlainSprite);
        for (const char* texture : { "tree", "''", s_ShaderID }) {
            CAPTURE(texture);
            camp.Add("Frame.thebble", "Sprite", s_TreeID, std::string("  PixelsPerUnit: 32\n  Texture: ") + texture + "\n");
            CHECK(camp.Check() == 1);
        }
    }

    TEST_CASE("A broken collider is one problem, and its file is named") {
        Camp camp;
        camp.Add("Frame.thebble", "Sprite", s_TreeID, std::string(s_PlainSprite) + "  Colliders: [{Type: Circle, Tag: Solid, Points: [[1, 1]], Radius: 0}]\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("Frame.thebble can't be read"));
    }

    TEST_CASE("The region of a sprite has to be inside its picture") {
        Camp camp;
        const std::string sheet = "  PixelsPerUnit: 32\n  Texture: " + camp.AddSheet(8) + "\n";
        auto countWith = [&](const std::string& region) {
            camp.Add("Frame.thebble", "Sprite", s_TreeID, sheet + "  Region: " + region + "\n");
            return camp.Check();
        };

        CHECK(countWith("[0, 0, 8, 8]") == 0);
        CHECK(countWith("[4, 6, 4, 2]") == 0);
        for (const char* region : { "[5, 0, 4, 8]", "[0, 7, 8, 2]", "[-1, 0, 4, 4]", "[0, -1, 4, 4]", "[2147483647, 0, 8, 8]" }) {
            CAPTURE(region);
            CHECK(countWith(region) == 1);
        }

        CHECK(camp.HasError("8 x 8"));
    }

    TEST_CASE("The border of a sprite has to leave something in the middle") {
        Camp camp;
        std::string sheet = "  PixelsPerUnit: 32\n  Texture: " + camp.AddSheet() + "\n";
        auto countWith = [&](const std::string& data) {
            camp.Add("Frame.thebble", "Sprite", s_TreeID, sheet + data);
            return camp.Check();
        };

        CHECK(countWith("  Border: {Left: 1}\n") == 0);
        CHECK(countWith("  Border: {Left: 1, Right: 1}\n") == 1);
        CHECK(camp.HasError("The picture is 2 x 2"));

        sheet = "  PixelsPerUnit: 32\n  Texture: " + camp.AddSheet(16) + "\n  Region: [0, 0, 8, 8]\n";
        CHECK(countWith("  Border: {Left: 3, Right: 4, Middle: Repeat}\n") == 0);
        CHECK(countWith("  Border: {Bottom: 4, Top: 4}\n") == 1);
        CHECK(camp.HasError("The picture is 8 x 8"));

        CHECK(countWith("  Border: {Left: 3, Middle: 1}\n") == 0);
        CHECK(countWith("  Border: {Left: 3, Middle: 7}\n") == 1);
        CHECK(countWith("  Border: {Left: 3, Middle: Repaet}\n") == 1);
        CHECK(camp.HasError("Did you mean Repeat?"));
    }

    TEST_CASE("A texture can be sharp or smooth, and nothing else") {
        Camp camp;
        auto countWith = [&](const std::string& data) {
            camp.AddTexture(data, MakePicture(2));
            return camp.Check();
        };

        CHECK(countWith("  {}\n") == 0);
        CHECK(countWith("  Enlarged: Sharp\n") == 0);
        CHECK(countWith("  Enlarged: Smooth\n") == 0);
        CHECK(countWith("  Enlarged: 1\n") == 0);
        CHECK(countWith("  Enlarged: 7\n") == 1);
        CHECK(countWith("  Enlarged: [Smooth]\n") == 1);
        CHECK(countWith("  words\n") == 1);

        CHECK(countWith("  Enlarged: Smoth\n") == 1);
        CHECK(camp.HasError("Did you mean Smooth?"));
    }

    TEST_CASE("A texture without a picture is one problem, also when a sprite shows it") {
        Camp camp;
        camp.Add("Frame.thebble", "Sprite", s_ShaderID, std::string("  PixelsPerUnit: 32\n  Texture: ") + s_TreeID + "\n  Region: [0, 0, 8, 8]\n  Border: {Left: 3}\n");

        camp.Add("Icons.thebble", "Texture", s_TreeID, "  {}\n");
        CHECK(camp.Check() == 1);

        camp.AddTexture("  {}\n", "just words");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasWarning("above is in Icons.thebble"));
    }

    TEST_CASE("Each mistake in a text table is a problem with its file and line") {
        Camp camp;
        camp.Add("Menu.thebble", "TextTable", s_TreeID, "  Texts:\n    Go: { Note: For the menu, en: Go, de: \"\" }\n");
        CHECK(camp.Check() == 0);

        camp.Add("Menu.thebble", "TextTable", s_TreeID, "  Texts:\n    Go: { en: Go, sir, de: }\n    Stop: Halt\n");
        CHECK(camp.Check() == 3);
        CHECK(camp.HasError("Menu.thebble, line 8: sir of Go has no words"));
        CHECK(camp.HasError("Menu.thebble, line 8: de of Go has no words"));
        CHECK(camp.HasError("Menu.thebble, line 9: Stop needs its languages"));

        camp.Add("Menu.thebble", "TextTable", s_TreeID, "  Texts:\n    Go: { en: {Laps} laps }\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("needs quotes around it"));

        camp.Add("Menu.thebble", "TextTable", s_TreeID, "  Texts: [Go]\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("Texts must be a map"));
    }

    TEST_CASE("A mistake in a data table and a link of a row to a missing asset are problems") {
        Camp camp;
        camp.Add("Tires.thebble", "DataTable", s_TreeID, "  Row: Tire\n  Rows:\n    Soft: { Grip: 1.5 }\n");
        CHECK(camp.Check() == 0);

        camp.Add("Tires.thebble", "DataTable", s_TreeID, "  Row: Tire\n  Rows:\n    Soft: { Grip: 1.5 }\n    Hard:\n    Soft: {}\n");
        CHECK(camp.Check() == 2);
        CHECK(camp.HasError("Tires.thebble, line 10: Hard needs its fields"));
        CHECK(camp.HasError("Tires.thebble, line 11: Soft is there twice"));

        camp.Add("Tires.thebble", "DataTable", s_TreeID, std::string("  Row: Tire\n  Rows:\n    Soft: { Icon: ") + s_ShaderID + " }\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("Tires.thebble needs an asset that is missing"));
    }

    TEST_CASE("The same ID in two data tables is a problem if their rows are of one type") {
        Camp camp;
        camp.Add("Tires.thebble", "DataTable", s_TreeID, "  Row: Tire\n  Rows: { Soft: {}, Hard: {} }\n");
        camp.Add("Tracks.thebble", "DataTable", s_ShaderID, "  Row: Track\n  Rows: { Soft: {} }\n");
        CHECK(camp.Check() == 0);

        camp.Add("Tracks.thebble", "DataTable", s_ShaderID, "  Row: Tire\n  Rows: { Soft: {} }\n");
        CHECK(camp.Check() == 1);
        CHECK(camp.HasError("The Tire Soft is in Tires.thebble and again in Tracks.thebble. The first one is used"));
    }

    TEST_CASE("Rows without a type or an ID aren't the same row") {
        Camp camp;
        camp.Add("Tires.thebble", "DataTable", s_TreeID, "  Rows: { Soft: {} }\n");
        camp.Add("Tracks.thebble", "DataTable", s_ShaderID, "  Rows: { Soft: {} }\n");
        CHECK(camp.Check() == 2);

        camp.Add("Tires.thebble", "DataTable", s_TreeID, "  Row: Tire\n  Rows: { ~: {} }\n");
        camp.Add("Tracks.thebble", "DataTable", s_ShaderID, "  Row: Tire\n  Rows: { ~: {} }\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A row with the fields Points and Tag isn't a shape") {
        Camp camp;
        camp.Add("Levels.thebble", "DataTable", s_TreeID, "  Row: Level\n  Rows:\n    Easy: { Points: 100, Tag: Bonus }\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("Notes of a dialogue with the names Points and Tag aren't a shape") {
        Camp camp;
        camp.Add("Smith.thebble", "Dialogue", s_TreeID, "  Parts:\n    Start:\n      - { Say: Hi, Notes: { Points: 5, Tag: Boss } }\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("Texts with the IDs Points and Tag aren't a shape") {
        Camp camp;
        camp.Add("Menu.thebble", "TextTable", s_TreeID, "  Texts:\n    Points: { en: Points }\n    Tag: { en: Tag }\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("A tileset needs a texture") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_ShaderID, s_PlainSprite);

        const std::string sprite = std::string("  Texture: ") + s_ShaderID + "\n";
        for (const std::string& texture : { std::string("  words\n"), std::string("  TileSize: [32, 32]\n"), std::string("  Texture: ~\n"), std::string("  Texture: [1]\n"), std::string("  Texture: tree\n"), sprite }) {
            CAPTURE(texture);
            camp.Add("Meadow.thebble", "TileSet", s_TreeID, texture);
            CHECK(camp.Check() == 1);
        }
    }

    TEST_CASE("An action no gamepad can reach is a warning and not a problem") {
        Camp camp;
        camp.AddStartScene();
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape]}\n");
        CHECK(camp.CountWarnings() == 1);
        CHECK(camp.Check() == 0);

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape, Pad.Start]}\n");
        CHECK(camp.CountWarnings() == 0);
    }
}
