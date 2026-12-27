#include <doctest/doctest.h>

#include <Thane.h>
#include <Core/PackagedFiles.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Camp  );
    Str( Water );

    constexpr char s_File[]            = "Camp.thane";
    constexpr char s_Assets[]          = "content";
    constexpr char s_Raw[]             = "my art";
    constexpr char s_Save[]            = "Slot 1";

    const std::string s_UIStart        = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nUI:\n";
    const std::string s_InputStart     = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nInput:\n";
    const std::string s_CollisionStart = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nCollision:\n";

    bool Loads(const TempFolder& folder, const std::string& text) {
        REQUIRE(SaveFile(folder / s_File, text));
        return ProjectSettings::Load(folder / s_File).has_value();
    }
}

TEST_SUITE("ProjectSettings") {
    TEST_CASE("A project comes back from its file as it was") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Name = Str::Camp;
        camp.AssetFolder = s_Assets;
        camp.RawFolder = s_Raw;
        camp.WindowSize = { 640, 360 };
        camp.Icon = Thane::GUID::Generate();
        camp.StartScene = Thane::GUID::Generate();
        camp.StartSave = s_Save;
        camp.PlayerFolder = Str::Camp;
        camp.ActionSets = { Thane::GUID::Generate(), Thane::GUID::Generate() };
        camp.FallbackFonts = { Thane::GUID::Generate(), Thane::GUID::Generate() };
        REQUIRE(camp.Save(folder / s_File));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File).value();
        CHECK(loaded.FallbackFonts == camp.FallbackFonts);
        CHECK(loaded.Name == camp.Name);
        CHECK(loaded.Folder == folder.Path());
        CHECK(loaded.AssetFolder == camp.AssetFolder);
        CHECK(loaded.RawFolder == camp.RawFolder);
        CHECK(loaded.WindowSize.X == 640);
        CHECK(loaded.WindowSize.Y == 360);
        CHECK(loaded.Icon == camp.Icon);
        CHECK(loaded.StartScene == camp.StartScene);
        CHECK(loaded.StartSave == camp.StartSave);
        CHECK(loaded.PlayerFolder == camp.PlayerFolder);
        CHECK(loaded.ActionSets == camp.ActionSets);
    }

    TEST_CASE("The window, icon, start scene and saves can be left out") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n"));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File).value();
        CHECK(loaded.Name == Str::Camp);
        CHECK(loaded.WindowSize.X == ProjectSettings().WindowSize.X);
        CHECK_FALSE(loaded.Icon.IsValid());
        CHECK_FALSE(loaded.StartScene.IsValid());
        CHECK(loaded.StartSave.empty());
        CHECK(loaded.PlayerFolder.empty());
    }

    TEST_CASE("A broken project file gives no project") {
        TempFolder folder;
        CHECK_FALSE(ProjectSettings::Load(folder / s_File));

        CHECK_FALSE(Loads(folder, ""));
        CHECK_FALSE(Loads(folder, "just words"));
        CHECK_FALSE(Loads(folder, "Name: Camp\n"));
        CHECK_FALSE(Loads(folder, "Project: 1\nName: [unfinished\n"));
        CHECK_FALSE(Loads(folder, "Project: 99\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n"));
        CHECK_FALSE(Loads(folder, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nIcon: tree\n"));
    }

    TEST_CASE("Fallback fonts are a list of IDs") {
        TempFolder folder;
        const std::string start = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nFallbackFonts:";

        CHECK(Loads(folder, start + "\n"));
        CHECK(Loads(folder, start + " []\n"));

        ErrorLog log;
        CHECK_FALSE(Loads(folder, start + " Han\n"));
        CHECK_FALSE(Loads(folder, start + " [Han]\n"));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("FallbackFonts must be a list of IDs (line 5)") != std::string::npos);
        CHECK(log.Errors[1].find("this isn't an ID (line 5)") != std::string::npos);
    }

    TEST_CASE("An empty ID in a list isn't saved, so the project can still be loaded") {
        TempFolder folder;
        ProjectSettings camp;
        camp.Name = Str::Camp;
        camp.RawFolder = s_Raw;
        camp.ActionSets = { Thane::GUID(), Thane::GUID::Generate() };
        camp.FallbackFonts = { Thane::GUID::Generate(), Thane::GUID() };

        ErrorLog log;
        CHECK(camp.Save(folder / s_File));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("ActionSets") != std::string::npos);
        CHECK(log.Errors[1].find("FallbackFonts") != std::string::npos);

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File).value();
        CHECK(loaded.ActionSets == std::vector { camp.ActionSets[1] });
        CHECK(loaded.FallbackFonts == std::vector { camp.FallbackFonts[0] });
    }

    TEST_CASE("The size of the font atlas is a whole number a graphics card can use") {
        TempFolder folder;
        const std::string start = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nFontAtlasSize: ";
        CHECK(Loads(folder, start + "\n"));

        for (int size : { 256, 2048, 16384 }) {
            REQUIRE(Loads(folder, start + std::to_string(size) + "\n"));
            ProjectSettings camp = ProjectSettings::Load(folder / s_File).value();
            CHECK(camp.FontAtlasSize == size);

            REQUIRE(camp.Save(folder / s_File));
            CHECK(ProjectSettings::Load(folder / s_File).value().FontAtlasSize == size);
        }

        ErrorLog log;
        for (const char* size : { "0", "-1024", "255", "16385", "1024.5", "large" }) {
            CHECK_FALSE(Loads(folder, start + size + "\n"));
            CHECK(log.Errors.back().find("FontAtlasSize must be a whole number of pixels from 256 to 16384 (line 5)") != std::string::npos);
        }

        CHECK(log.Errors.size() == 6);
    }

    TEST_CASE("How sharp letters are is a whole number that fits the size of the atlas") {
        TempFolder folder;
        const std::string start = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n";
        CHECK(Loads(folder, start + "FontSharpness:\n"));
        CHECK(ProjectSettings::Load(folder / s_File).value().FontSharpness == 64);

        for (int sharpness : { 32, 100, 256 }) {
            REQUIRE(Loads(folder, start + "FontSharpness: " + std::to_string(sharpness) + "\n"));
            ProjectSettings camp = ProjectSettings::Load(folder / s_File).value();
            CHECK(camp.FontSharpness == sharpness);

            REQUIRE(camp.Save(folder / s_File));
            CHECK(ProjectSettings::Load(folder / s_File).value().FontSharpness == sharpness);
        }

        ErrorLog log;
        for (const char* sharpness : { "31", "257", "64.5", "very" }) {
            CHECK_FALSE(Loads(folder, start + "FontSharpness: " + sharpness + "\n"));
            CHECK(log.Errors.back().find("FontSharpness must be a whole number of pixels from 32 to 256 (line 5)") != std::string::npos);
        }

        CHECK(Loads(folder, start + "FontAtlasSize: 512\nFontSharpness: 128\n"));
        CHECK_FALSE(Loads(folder, start + "FontAtlasSize: 512\nFontSharpness: 129\n"));
        CHECK(log.Errors.back().find("FontAtlasSize must be at least 4 times FontSharpness (line 6)") != std::string::npos);
        CHECK(log.Errors.size() == 5);
    }

    TEST_CASE("The size of a collision cell is any number above zero") {
        TempFolder folder;
        const std::string start = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nCollisionCellSize: ";
        CHECK(Loads(folder, start + "\n"));
        CHECK(ProjectSettings::Load(folder / s_File).value().CollisionCellSize == 2.0f);

        for (const char* size : { "0.25", "64" }) {
            REQUIRE(Loads(folder, start + size + "\n"));
            const ProjectSettings camp = ProjectSettings::Load(folder / s_File).value();
            CHECK(camp.CollisionCellSize == std::stof(size));

            REQUIRE(camp.Save(folder / s_File));
            CHECK(ProjectSettings::Load(folder / s_File).value().CollisionCellSize == std::stof(size));
        }

        ErrorLog log;
        for (const char* size : { "0", "-2", "large", ".inf", ".nan", "[2, 2]" }) {
            CHECK_FALSE(Loads(folder, start + size + "\n"));
            CHECK(log.Errors.back().find("CollisionCellSize must be a number above 0 (line 5)") != std::string::npos);
        }
        CHECK(log.Errors.size() == 6);
    }

    TEST_CASE("A project that couldn't be loaded again isn't saved, and the file stays as it was") {
        TempFolder folder;
        ProjectSettings camp;
        camp.Name = Str::Camp;
        camp.RawFolder = s_Raw;
        REQUIRE(camp.Save(folder / s_File));

        ProjectSettings largeLetters = camp;
        largeLetters.FontAtlasSize = 100000;
        ProjectSettings tooSharp = camp;
        tooSharp.FontAtlasSize = 512;
        tooSharp.FontSharpness = 256;
        ProjectSettings noCells = camp;
        noCells.CollisionCellSize = 0.0f;
        ProjectSettings noSize = camp;
        noSize.UI.DesignSize = { 640, 0 };
        ProjectSettings noPress = camp;
        noPress.Input.AxisSide = { 2.0f, 0.5f };

        const std::pair<ProjectSettings, const char*> mistakes[] = {
            { largeLetters, "FontAtlasSize" },
            { tooSharp, "FontSharpness" },
            { noCells, "CollisionCellSize" },
            { noSize, "DesignSize" },
            { noPress, "AxisSide" }
        };
        for (const auto& [mistake, named] : mistakes) {
            ErrorLog log;
            CHECK_FALSE(mistake.Save(folder / s_File));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(named) != std::string::npos);
        }

        CHECK(ProjectSettings::Load(folder / s_File).value().Name == Str::Camp);
    }

    TEST_CASE("A game uses the project beside it, wherever it was built") {
        const std::string name = Thane::GUID::Generate().ToString() + ProjectSettings::Extension;
        const std::filesystem::path beside = PackagedFiles::GetProgramFolder() / name;
        REQUIRE(SaveFile(beside, std::string("Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n")));

        ProjectSettings loaded = ProjectSettings::LoadOrExit("/not/on/this/computer/" + name);
        std::filesystem::remove(beside);

        CHECK(loaded.Name == Str::Camp);
        CHECK(loaded.Folder == PackagedFiles::GetProgramFolder());
    }

    TEST_CASE("Why a project can't be read is said in words") {
        TempFolder folder;

        std::string problem;
        CHECK_FALSE(ProjectSettings::Load(folder / s_File, &problem));
        CHECK(problem.find("can't be opened") != std::string::npos);

        REQUIRE_FALSE(Loads(folder, "Project: 1\nName: Camp\nWindowSize: [1280, 720\nAssetFolder: assets\n"));
        CHECK_FALSE(ProjectSettings::Load(folder / s_File, &problem));
        CHECK(problem.find("(line 4)") != std::string::npos);
        CHECK(problem.find("yaml") == std::string::npos);

        REQUIRE_FALSE(Loads(folder, "Project: 99\n"));
        CHECK_FALSE(ProjectSettings::Load(folder / s_File, &problem));
        CHECK(problem == "this was saved by a newer version of Thane");

        const std::string camp = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n";
        for (const std::string key : { "Name", "AssetFolder", "RawFolder" }) {
            std::string misspelled = camp;
            misspelled.insert(misspelled.find(key + ":"), "My");

            REQUIRE_FALSE(Loads(folder, misspelled));
            CHECK_FALSE(ProjectSettings::Load(folder / s_File, &problem));
            CHECK(problem == key + " is missing");
        }
    }

    TEST_CASE("A list where one name belongs is an error with its line") {
        TempFolder folder;
        const std::string camp = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n";
        REQUIRE(Loads(folder, camp + "StartSave:\nPlayerFolder:\n"));

        ErrorLog log;
        CHECK_FALSE(Loads(folder, camp + "StartSave: [Slot1]\n"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors.front().find("line 5") != std::string::npos);

        CHECK_FALSE(Loads(folder, camp + "StartSave: Slot1\nPlayerFolder: { Camp: 1 }\n"));
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors.back().find("line 6") != std::string::npos);
    }

    TEST_CASE("Collision tags and their answers come back from the file") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Collision.AddTag(Str::Water));
        camp.Collision.SetAnswer(Str::Water, CollisionTags::Body, CollisionAnswer::Block);
        camp.Collision.SetAnswer(Str::Water, Str::Water, CollisionAnswer::Overlap);
        camp.Collision.SetAnswer(CollisionTags::Body, CollisionTags::Body, CollisionAnswer::Ignore);
        REQUIRE(camp.Save(folder / s_File));

        const CollisionTags loaded = ProjectSettings::Load(folder / s_File).value().Collision;
        REQUIRE(loaded.GetNames() == camp.Collision.GetNames());
        for (uint32_t first = 0; first < loaded.GetNames().size(); first++) {
            for (uint32_t second = 0; second < loaded.GetNames().size(); second++)
                CHECK(loaded.GetAnswer(first, second) == camp.Collision.GetAnswer(first, second));
        }
    }

    TEST_CASE("Everything about the input comes back from the file") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        camp.Input.DeadZones[GamepadCode::LeftStick] = { 0.05f, 0.1f, 0.95f };
        camp.Input.PressPoints[GamepadCode::RightTrigger] = { 0.2f, 0.1f };
        camp.Input.AxisSide = { 0.7f, 0.6f };
        camp.Input.GamepadWithoutFocus = true;
        camp.Input.KeyboardPrompts = Thane::GUID::Generate();
        camp.Input.GamepadPrompts[GamepadKind::Switch] = Thane::GUID::Generate();
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Pad.LeftStick: {RestsUpTo: 0.05, MovesFrom: 0.1, FullFrom: 0.95}") != std::string::npos);
        CHECK(text.find("Pad.RightTrigger: {PressedFrom: 0.2, LetGoBelow: 0.1}") != std::string::npos);
        CHECK(text.find("AxisSide: {PressedFrom: 0.7, LetGoBelow: 0.6}") != std::string::npos);

        InputSettings loaded = ProjectSettings::Load(folder / s_File).value().Input;
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).RestsUpTo == 0.05f);
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).MovesFrom == 0.1f);
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).FullFrom == 0.95f);
        CHECK(loaded.GetPressPoint(GamepadCode::RightTrigger).PressedFrom == 0.2f);
        CHECK(loaded.GetPressPoint(GamepadCode::RightTrigger).LetGoBelow == 0.1f);
        CHECK(loaded.AxisSide.PressedFrom == 0.7f);
        CHECK(loaded.AxisSide.LetGoBelow == 0.6f);
        CHECK(loaded.GamepadWithoutFocus);
        CHECK(loaded.KeyboardPrompts == camp.Input.KeyboardPrompts);
        CHECK(loaded.GamepadPrompts == camp.Input.GamepadPrompts);
    }

    TEST_CASE("A project that sets nothing for its input doesn't write about it") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Input") == std::string::npos);
    }

    TEST_CASE("A number that is left out of a dead zone keeps its usual value") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, s_InputStart + "  DeadZones:\n    Pad.LeftStick: { MovesFrom: 0.3 }\n"));

        DeadZone zone = ProjectSettings::Load(folder / s_File).value().Input.GetDeadZone(GamepadCode::LeftStick);
        CHECK(zone.MovesFrom == 0.3f);
        CHECK(zone.RestsUpTo == DeadZone().RestsUpTo);
        CHECK(zone.FullFrom == DeadZone().FullFrom);
    }

    TEST_CASE("Input mistakes in the file are refused, and the error names the word") {
        const std::pair<const char*, const char*> mistakes[] = {
            { "  DeadZone:\n    Pad.LeftStick: {}\n", "DeadZones" },
            { "  DeadZones:\n    Pad.LeftStik: {}\n", "Pad.LeftStick" },
            { "  DeadZones:\n    Pad.LeftStick: { MoveFrom: 0.2 }\n", "MovesFrom" },
            { "  DeadZones:\n    Pad.LeftStick: { MovesFrom: big }\n", "bad conversion" },
            { "  DeadZones:\n    Pad.LeftStick: { MovesFrom: 0.05 }\n", "Pad.LeftStick" },
            { "  PressPoints:\n    Pad.RightTrigger: { PressFrom: 0.2 }\n", "PressedFrom" },
            { "  AxisSide: { PressedFrom: 2 }\n", "AxisSide" },
            { "  GamepadWithoutFocus: sometimes\n", "GamepadWithoutFocus must be true or false" },
            { "  Prompts: { Keybord: ~ }\n", "Keyboard" },
            { "  Prompts: { Xbox: green }\n", "isn't an ID" }
        };

        for (const auto& [text, named] : mistakes) {
            TempFolder folder;
            ErrorLog log;
            CHECK_FALSE(Loads(folder, s_InputStart + text));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(named) != std::string::npos);
        }
    }

    TEST_CASE("What the UI is made for comes back from the file, without what the player chose") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        camp.UI.DesignSize = { 640, 360 };
        camp.UI.Fit = UIFit::Both;
        camp.UI.WholeSteps = true;
        camp.UI.Scale = 1.5f;
        camp.UI.TextScale = 2.0f;
        camp.UI.Style = CreateRef<UIStyle>();
        camp.UI.SoundVolume = 0.25f;
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Fit: Both") != std::string::npos);
        CHECK(text.find("Scale") == std::string::npos);

        UISettings loaded = ProjectSettings::Load(folder / s_File).value().UI;
        CHECK(loaded.Style.GetID() == camp.UI.Style.Get()->GetID());
        CHECK(loaded.DesignSize == Vec2i(640, 360));
        CHECK(loaded.Fit == UIFit::Both);
        CHECK(loaded.WholeSteps);
        CHECK(loaded.SoundVolume == 0.25f);
        CHECK(loaded.Scale == 1.0f);
        CHECK(loaded.TextScale == 1.0f);
    }

    TEST_CASE("A project with the usual UI doesn't write about it") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("UI") == std::string::npos);

        CHECK(ProjectSettings::Load(folder / s_File).value().UI.DesignSize == UISettings().DesignSize);
    }

    TEST_CASE("UI mistakes in the file are refused, and the error names the word") {
        const std::pair<const char*, const char*> mistakes[] = {
            { "  DesignSiz: [640, 360]\n", "DesignSize" },
            { "  DesignSize: 640\n", "DesignSize must be two whole numbers" },
            { "  DesignSize: [640, wide]\n", "DesignSize must be two whole numbers" },
            { "  Scale: 2\n", "Scale is the player's" },
            { "  TextScale: 2\n", "TextScale is the player's" },
            { "  DesignSize: [640, 0]\n", "DesignSize must be above 0" },
            { "  Fit: Heigth\n", "Did you mean Height" },
            { "  Fit: [Width]\n", "one name" },
            { "  WholeSteps: 2.5\n", "WholeSteps must be true or false" },
            { "  Style: Dark\n", "this isn't an ID" },
            { "  SoundVolume: loud\n", "SoundVolume must be a number" },
            { "  SoundVolume: -1\n", "SoundVolume must be 0 or a number above it" }
        };

        for (const auto& [text, named] : mistakes) {
            TempFolder folder;
            ErrorLog log;
            CHECK_FALSE(Loads(folder, s_UIStart + text));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(named) != std::string::npos);
        }
    }

    TEST_CASE("The languages come back from the file, the main one first") {
        TempFolder folder;
        ProjectSettings camp;
        camp.Name = Str::Camp;
        camp.RawFolder = s_Raw;
        camp.Languages = { { "no", "Norsk" }, { "pt-BR", "Português (Brasil)" } };
        REQUIRE(camp.Save(folder / s_File));

        WarningLog warnings;
        CHECK(ProjectSettings::Load(folder / s_File).value().Languages == camp.Languages);
        CHECK(warnings.Warnings.empty());

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("- {Code: no, Name: Norsk}") != std::string::npos);

        camp.Languages.push_back({ "NO", "Norsk" });
        ErrorLog log;
        CHECK_FALSE(camp.Save(folder / s_File));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("NO is there twice") != std::string::npos);

        camp.Languages.clear();
        REQUIRE(camp.Save(folder / s_File));
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Languages") == std::string::npos);
        CHECK(ProjectSettings::Load(folder / s_File).value().Languages.empty());
    }

    TEST_CASE("A language has its own signs in numbers, and only those that are unusual are written") {
        TempFolder folder;
        ProjectSettings camp;
        camp.Name = Str::Camp;
        camp.RawFolder = s_Raw;
        camp.Languages = { { "en", "English" }, { "de", "Deutsch", ",", "." }, { "fr", "Français", ",", " " } };
        REQUIRE(camp.Save(folder / s_File));
        CHECK(ProjectSettings::Load(folder / s_File).value().Languages == camp.Languages);

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("- {Code: en, Name: English}") != std::string::npos);
        CHECK(text.find("- {Code: de, Name: Deutsch, DecimalPoint: \",\", Thousands: .}") != std::string::npos);
    }

    TEST_CASE("Mistakes in the languages are refused, and the error names the line") {
        TempFolder folder;
        const std::string start = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nLanguages:";
        CHECK(Loads(folder, start + "\n"));

        const std::pair<const char*, const char*> mistakes[] = {
            { " en", "must be a list, such as - { Code: en, Name: English } (line 5)" },
            { "\n  - en", "must be a list, such as - { Code: en, Name: English } (line 6)" },
            { "\n  - { Code: en, Name: English }\n  - { Code: de }", "de needs a Name, for the menu where the player chooses (line 7)" },
            { "\n  - { Name: English }", "a language needs a Code, such as en or pt-BR (line 6)" },
            { "\n  - { Code: [en], Name: English }", "this must be one name (line 6)" },
            { "\n  - { Cod: en, Name: English }", "Cod isn't known here. Did you mean Code (line 6)" },
            { "\n  - { Code: de, Name: Deutsch, DecimalPoint: , }", "DecimalPoint has nothing behind it. A comma needs quotes, such as \",\" (line 6)" },
            { "\n  - { Code: de, Name: Deutsch, DecimalPoint: \"\" }", "de needs a DecimalPoint, such as \",\", or none for the usual one (line 6)" },
            { "\n  - { Code: de, Name: Deutsch, Thousands: . }", "de has the same sign as DecimalPoint and as Thousands, so 1.500 could be two numbers (line 6)" },
            { "\n  - { Code: de, Name: Deutsch, Thousand: . }", "Thousand isn't known here. Did you mean Thousands (line 6)" },
            { "\n  - { Code: en, Name: English }\n  - { Code: en, Name: Again }", "en is there twice (line 7)" }
        };
        for (const auto& [languages, problem] : mistakes) {
            CAPTURE(problem);
            ErrorLog log;
            CHECK_FALSE(Loads(folder, start + languages + "\n"));
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(problem) != std::string::npos);
        }
    }

    TEST_CASE("Collision mistakes in the file are refused") {
        TempFolder folder;
        CHECK(Loads(folder, s_CollisionStart + "  Tags: [Water, Water]\n  Block:\n    - [Water, Body]\n    - [Body, Water]\n"));

        CHECK_FALSE(Loads(folder, s_CollisionStart + "  Block:\n    - [Water, Body]\n"));
        CHECK_FALSE(Loads(folder, s_CollisionStart + "  Block:\n    - [Body]\n"));
        CHECK_FALSE(Loads(folder, s_CollisionStart + "  Block:\n    - [Solid, Trigger]\n  Overlap:\n    - [Trigger, Solid]\n"));
    }
}
