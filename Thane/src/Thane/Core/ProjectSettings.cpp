#include "ProjectSettings.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Core/ErrorBox.h>
#include <Core/PackagedFiles.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/EnumNames.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Project     );
    Str( Name        );

    Str( AssetFolder );
    Str( RawFolder   );

    Str( WindowSize  );
    Str( Icon        );

    Str( StartScene   );
    Str( StartSave    );
    Str( PlayerFolder );

    Str( ActionSets  );
    Str( Collision   );
    Str( CollisionCellSize );
    Str( Input       );
    Str( UI          );

    Str( Languages    );
    Str( Code         );
    Str( DecimalPoint );
    Str( Thousands    );

    Str( FallbackFonts );
    Str( FontAtlasSize );
    Str( FontSharpness );

    Str( Tags        );
    Str( Block       );
    Str( Overlap     );
    Str( Ignore      );

    Str( DeadZones   );
    Str( RestsUpTo   );
    Str( MovesFrom   );
    Str( FullFrom    );

    Str( PressPoints );
    Str( AxisSide    );
    Str( PressedFrom );
    Str( LetGoBelow  );

    Str( GamepadWithoutFocus );

    Str( Prompts     );
    Str( Keyboard    );

    Str( DesignSize  );
    Str( Fit         );
    Str( WholeSteps  );
    Str( Style       );
    Str( Scale       );
    Str( TextScale   );
    Str( SoundVolume );

    static constexpr const char* s_ProjectKeys[] = {
        Str::Project,      Str::Name,
        Str::AssetFolder,  Str::RawFolder,
        Str::WindowSize,   Str::Icon,
        Str::StartScene,   Str::StartSave,
        Str::PlayerFolder, Str::ActionSets,
        Str::Collision,    Str::Input,
        Str::UI,           Str::Languages,
        Str::FallbackFonts, Str::FontAtlasSize,
        Str::FontSharpness, Str::CollisionCellSize
    };

    static const std::pair<const char*, CollisionAnswer> s_AnswerKeys[] = {
        { Str::Block,   CollisionAnswer::Block },
        { Str::Overlap, CollisionAnswer::Overlap },
        { Str::Ignore,  CollisionAnswer::Ignore }
    };

    LogStr( BrokenID,      "this isn't an ID" );
    LogStr( BrokenName,    "this must be one name" );
    LogStr( BrokenTag,     "this collision tag can't be used" );
    LogStr( BrokenAnswer,  "this pair of collision tags already has another answer" );
    LogStr( UnknownWord,   " isn't known here. Did you mean " );
    LogStr( NotTrueFalse,  " must be true or false" );
    LogStr( NotANumber,    " must be a number" );
    LogStr( NotTwoNumbers, " must be two whole numbers" );
    LogStr( NotAList,      " must be a list of IDs" );
    LogStr( NotLanguages,  " must be a list, such as - { Code: en, Name: English }" );
    LogStr( NoSign,        " has nothing behind it. A comma needs quotes, such as \",\"" );
    LogStr( EmptyID,       " has an empty ID, which isn't saved" );
    LogStr( PlayersChoice, " is the player's, so the game sets it in code and not in the project" );
    LogStr( Missing,       " is missing" );
    LogStr( NotAProject,   "this isn't a project file" );
    LogStr( TooNew,        "this was saved by a newer version of Thane" );
    LogStr( CantOpen,      "this file can't be opened" );
    LogStr( OnLine,        " (line " );
    LogStr( BelongsBeside, ". It belongs beside the game, in " );
    LogStr( CantStart,     " can't start" );

    static void LogError(const std::filesystem::path& file, const std::string& problem) {
        LOG_ERR("[Project] %s: %s\n", file.u8string().c_str(), problem.c_str());
    }

    static std::string Describe(const YAML::Exception& error) {
        if (error.mark.is_null())
            return error.msg;

        return error.msg + LogStr::OnLine + std::to_string(error.mark.line + 1) + ")";
    }

    static GUID ReadID(const YAML::Node& node) {
        if (!node)
            return GUID();

        GUID id = GUID::FromString(node.as<std::string>());
        if (!id.IsValid())
            throw YAML::RepresentationException(node.Mark(), LogStr::BrokenID);

        return id;
    }

    static std::string ReadTextOrThrow(const YAML::Node& node) {
        if (!IsMissing(node) && !node.IsScalar())
            throw YAML::RepresentationException(node.Mark(), LogStr::BrokenName);

        return ReadText(node);
    }

    static std::string ReadRequired(const YAML::Node& root, const std::string& key) {
        if (!root[key])
            throw YAML::RepresentationException(YAML::Mark::null_mark(), key + LogStr::Missing);

        return ReadTextOrThrow(root[key]);
    }

    static YAML::Node SaveCollision(const CollisionTags& tags) {
        const CollisionTags builtIn;
        const std::vector<std::string>& names = tags.GetNames();

        YAML::Node saved;
        for (size_t i = builtIn.GetNames().size(); i < names.size(); i++)
            saved[Str::Tags].push_back(names[i]);

        for (uint32_t first = 0; first < names.size(); first++) {
            for (uint32_t second = first; second < names.size(); second++) {
                CollisionAnswer usual = second < builtIn.GetNames().size() ? builtIn.GetAnswer(first, second) : CollisionAnswer::Ignore;
                CollisionAnswer answer = tags.GetAnswer(first, second);
                if (answer == usual)
                    continue;

                YAML::Node pair(std::vector<std::string> { names[first], names[second] });
                pair.SetStyle(YAML::EmitterStyle::Flow);

                for (const auto& [key, keyAnswer] : s_AnswerKeys) {
                    if (keyAnswer == answer)
                        saved[key].push_back(pair);
                }
            }
        }

        return saved;
    }

    static CollisionTags LoadCollision(const YAML::Node& saved) {
        CollisionTags tags;
        for (const YAML::Node& name : saved[Str::Tags]) {
            if (!tags.AddTag(name.as<std::string>()))
                throw YAML::RepresentationException(name.Mark(), LogStr::BrokenTag);
        }

        std::map<std::set<std::string>, CollisionAnswer> answers;
        for (const auto& [key, answer] : s_AnswerKeys) {
            for (const YAML::Node& pair : saved[key]) {
                auto names = pair.as<std::array<std::string, 2>>();
                if (!tags.SetAnswer(names[0], names[1], answer))
                    throw YAML::RepresentationException(pair.Mark(), LogStr::BrokenTag);

                if (answers.insert({ { names[0], names[1] }, answer }).first->second != answer)
                    throw YAML::RepresentationException(pair.Mark(), LogStr::BrokenAnswer);
            }
        }

        return tags;
    }

    static void CheckKeysAreKnown(const YAML::Node& saved, const std::vector<std::string>& known) {
        for (const auto& entry : saved) {
            std::string key = entry.first.as<std::string>();
            if (std::find(known.begin(), known.end(), key) == known.end())
                throw YAML::RepresentationException(entry.first.Mark(), key + LogStr::UnknownWord + FindClosest(key, known));
        }
    }

    static void LoadNumber(const YAML::Node& saved, float& number) {
        if (saved)
            number = saved.as<float>();
    }

    static YAML::Node SaveDeadZone(const DeadZone& zone) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[Str::RestsUpTo] = zone.RestsUpTo;
        saved[Str::MovesFrom] = zone.MovesFrom;
        saved[Str::FullFrom] = zone.FullFrom;

        return saved;
    }

    static DeadZone LoadDeadZone(const YAML::Node& saved) {
        CheckKeysAreKnown(saved, { Str::RestsUpTo, Str::MovesFrom, Str::FullFrom });

        DeadZone zone;
        LoadNumber(saved[Str::RestsUpTo], zone.RestsUpTo);
        LoadNumber(saved[Str::MovesFrom], zone.MovesFrom);
        LoadNumber(saved[Str::FullFrom], zone.FullFrom);

        return zone;
    }

    static YAML::Node SavePressPoint(const PressPoint& point) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[Str::PressedFrom] = point.PressedFrom;
        saved[Str::LetGoBelow] = point.LetGoBelow;

        return saved;
    }

    static PressPoint LoadPressPoint(const YAML::Node& saved) {
        CheckKeysAreKnown(saved, { Str::PressedFrom, Str::LetGoBelow });

        PressPoint point;
        LoadNumber(saved[Str::PressedFrom], point.PressedFrom);
        LoadNumber(saved[Str::LetGoBelow], point.LetGoBelow);

        return point;
    }

    static YAML::Node SavePrompts(const InputSettings& input) {
        YAML::Node saved;
        if (input.KeyboardPrompts.IsValid())
            saved[Str::Keyboard] = input.KeyboardPrompts.ToString();

        for (const auto& [kind, set] : input.GamepadPrompts) {
            if (set.IsValid())
                saved[GamepadKindNames.at(kind)] = set.ToString();
        }

        return saved;
    }

    static void LoadPrompts(const YAML::Node& saved, InputSettings& input) {
        std::vector<std::string> known = { Str::Keyboard };
        for (const auto& [kind, name] : GamepadKindNames) {
            known.push_back(name);
            if (saved[name])
                input.GamepadPrompts[kind] = ReadID(saved[name]);
        }

        CheckKeysAreKnown(saved, known);
        input.KeyboardPrompts = ReadID(saved[Str::Keyboard]);
    }

    static YAML::Node SaveInputSettings(const InputSettings& input) {
        YAML::Node saved;
        for (const auto& [code, zone] : input.DeadZones)
            saved[Str::DeadZones][code.GetName()] = SaveDeadZone(zone);

        for (const auto& [code, point] : input.PressPoints)
            saved[Str::PressPoints][code.GetName()] = SavePressPoint(point);

        const PressPoint usual;
        if (input.AxisSide.PressedFrom != usual.PressedFrom || input.AxisSide.LetGoBelow != usual.LetGoBelow)
            saved[Str::AxisSide] = SavePressPoint(input.AxisSide);

        if (input.GamepadWithoutFocus)
            saved[Str::GamepadWithoutFocus] = true;

        YAML::Node prompts = SavePrompts(input);
        if (!prompts.IsNull())
            saved[Str::Prompts] = prompts;

        return saved;
    }

    static InputCode LoadInputCode(const YAML::Node& saved) {
        std::string name = saved.as<std::string>();
        InputCode code = InputCode::FromName(name);
        if (!code.IsKnown())
            throw YAML::RepresentationException(saved.Mark(), name + LogStr::UnknownWord + InputCode::FindSimilarName(name));

        return code;
    }

    static bool LoadBool(const YAML::Node& saved, const std::string& key) {
        bool value = false;
        if (!YAML::convert<bool>::decode(saved[key], value))
            throw YAML::RepresentationException(saved[key].Mark(), key + LogStr::NotTrueFalse);

        return value;
    }

    static InputSettings LoadInputSettings(const YAML::Node& saved) {
        CheckKeysAreKnown(saved, { Str::DeadZones, Str::PressPoints, Str::AxisSide, Str::GamepadWithoutFocus, Str::Prompts });

        InputSettings input;
        for (const auto& entry : saved[Str::DeadZones])
            input.DeadZones[LoadInputCode(entry.first)] = LoadDeadZone(entry.second);

        for (const auto& entry : saved[Str::PressPoints])
            input.PressPoints[LoadInputCode(entry.first)] = LoadPressPoint(entry.second);

        if (saved[Str::AxisSide])
            input.AxisSide = LoadPressPoint(saved[Str::AxisSide]);

        if (saved[Str::GamepadWithoutFocus])
            input.GamepadWithoutFocus = LoadBool(saved, Str::GamepadWithoutFocus);

        if (saved[Str::Prompts])
            LoadPrompts(saved[Str::Prompts], input);

        std::vector<std::string> problems = input.FindProblems();
        if (!problems.empty())
            throw YAML::RepresentationException(saved.Mark(), problems.front());

        return input;
    }

    static YAML::Node SaveUISettings(const UISettings& settings) {
        const UISettings usual;

        YAML::Node saved;
        if (settings.DesignSize != usual.DesignSize)
            saved[Str::DesignSize] = settings.DesignSize;

        if (settings.Fit != usual.Fit)
            saved[Str::Fit] = GetEnumNames<UIFit>().at(settings.Fit);

        if (settings.WholeSteps)
            saved[Str::WholeSteps] = true;

        if (settings.Style.GetID().IsValid())
            saved[Str::Style] = settings.Style.GetID().ToString();

        if (settings.SoundVolume != usual.SoundVolume)
            saved[Str::SoundVolume] = settings.SoundVolume;

        return saved;
    }

    static UIFit LoadUIFit(const YAML::Node& saved) {
        const std::string name = ReadTextOrThrow(saved);

        UIFit fit = UIFit::Height;
        if (FindByName(GetEnumNames<UIFit>(), name, fit))
            return fit;

        std::vector<std::string> known;
        for (const auto& [value, knownName] : GetEnumNames<UIFit>())
            known.push_back(knownName);

        throw YAML::RepresentationException(saved.Mark(), name + LogStr::UnknownWord + FindClosest(name, known));
    }

    static Vec2i LoadDesignSize(const YAML::Node& saved) {
        Vec2i size;
        if (!saved.IsSequence() || saved.size() != 2 || !YAML::convert<int>::decode(saved[0], size.X) || !YAML::convert<int>::decode(saved[1], size.Y))
            throw YAML::RepresentationException(saved.Mark(), std::string(Str::DesignSize) + LogStr::NotTwoNumbers);

        return size;
    }

    static UISettings LoadUISettings(const YAML::Node& saved) {
        for (const char* key : { Str::Scale, Str::TextScale }) {
            if (saved[key])
                throw YAML::RepresentationException(saved[key].Mark(), key + std::string(LogStr::PlayersChoice));
        }

        CheckKeysAreKnown(saved, { Str::DesignSize, Str::Fit, Str::WholeSteps, Str::Style, Str::SoundVolume });

        UISettings settings;
        if (saved[Str::DesignSize])
            settings.DesignSize = LoadDesignSize(saved[Str::DesignSize]);

        if (saved[Str::Fit])
            settings.Fit = LoadUIFit(saved[Str::Fit]);

        if (saved[Str::WholeSteps])
            settings.WholeSteps = LoadBool(saved, Str::WholeSteps);

        settings.Style = AssetRef<UIStyle>::WithoutLoading(ReadID(saved[Str::Style]));
        if (saved[Str::SoundVolume] && !YAML::convert<float>::decode(saved[Str::SoundVolume], settings.SoundVolume))
            throw YAML::RepresentationException(saved[Str::SoundVolume].Mark(), std::string(Str::SoundVolume) + LogStr::NotANumber);

        std::vector<std::string> problems = settings.FindProblems();
        if (!problems.empty())
            throw YAML::RepresentationException(saved.Mark(), problems.front());

        return settings;
    }

    static YAML::Node SaveLanguages(const std::vector<Language>& languages) {
        YAML::Node saved;
        for (const Language& language : languages) {
            YAML::Node entry;
            entry.SetStyle(YAML::EmitterStyle::Flow);
            entry[Str::Code] = language.Code;
            entry[Str::Name] = language.Name;

            if (language.DecimalPoint != Language().DecimalPoint)
                entry[Str::DecimalPoint] = language.DecimalPoint;
            if (language.Thousands != Language().Thousands)
                entry[Str::Thousands] = language.Thousands;

            saved.push_back(entry);
        }

        return saved;
    }

    // Without quotes, YAML takes a comma for the end of the entry
    static std::string LoadSign(const YAML::Node& language, const char* key, const std::string& usual) {
        const YAML::Node saved = language[key];
        if (!saved)
            return usual;
        if (saved.IsNull())
            throw YAML::RepresentationException(language.Mark(), key + std::string(LogStr::NoSign));

        return ReadTextOrThrow(saved);
    }

    static std::vector<Language> LoadLanguages(const YAML::Node& saved) {
        if (IsMissing(saved))
            return {};
        if (!saved.IsSequence())
            throw YAML::RepresentationException(saved.Mark(), std::string(Str::Languages) + LogStr::NotLanguages);

        std::vector<Language> languages;
        for (const YAML::Node& entry : saved) {
            if (!entry.IsMap())
                throw YAML::RepresentationException(entry.Mark(), std::string(Str::Languages) + LogStr::NotLanguages);

            CheckKeysAreKnown(entry, { Str::Code, Str::Name, Str::DecimalPoint, Str::Thousands });

            Language language { ReadTextOrThrow(entry[Str::Code]), ReadTextOrThrow(entry[Str::Name]) };
            language.DecimalPoint = LoadSign(entry, Str::DecimalPoint, language.DecimalPoint);
            language.Thousands = LoadSign(entry, Str::Thousands, language.Thousands);
            languages.push_back(language);

            const std::vector<std::string> problems = Languages::FindProblems(languages);
            if (!problems.empty())
                throw YAML::RepresentationException(entry.Mark(), problems.front());
        }

        return languages;
    }

    // An empty ID is left out, because the project couldn't be loaded with it.
    static void SaveIDs(const std::filesystem::path& file, YAML::Node& root, const char* key, const std::vector<GUID>& ids) {
        for (const GUID& id : ids) {
            if (id.IsValid())
                root[key].push_back(id.ToString());
            else
                LogError(file, key + std::string(LogStr::EmptyID));
        }
    }

    static std::vector<GUID> LoadFallbackFonts(const YAML::Node& saved) {
        if (!IsMissing(saved) && !saved.IsSequence())
            throw YAML::RepresentationException(saved.Mark(), std::string(Str::FallbackFonts) + LogStr::NotAList);

        std::vector<GUID> fonts;
        for (const YAML::Node& font : saved)
            fonts.push_back(ReadID(font));

        return fonts;
    }

    static int LoadPixels(const YAML::Node& saved, int usual) {
        constexpr int NotAWholeNumber = 0;

        if (IsMissing(saved))
            return usual;

        int pixels = 0;
        return YAML::convert<int>::decode(saved, pixels) ? pixels : NotAWholeNumber;
    }

    static void LoadFontSettings(const YAML::Node& root, ProjectSettings& project) {
        const YAML::Node atlasSize = root[Str::FontAtlasSize];
        project.FontAtlasSize = LoadPixels(atlasSize, Font::UsualAtlasSize);
        std::vector<std::string> problems = Font::FindProblems(project.FontAtlasSize, Font::UsualSharpness);
        if (!problems.empty())
            throw YAML::RepresentationException(atlasSize.Mark(), problems.front());

        const YAML::Node sharpness = root[Str::FontSharpness];
        project.FontSharpness = LoadPixels(sharpness, Font::UsualSharpness);
        problems = Font::FindProblems(project.FontAtlasSize, project.FontSharpness);
        if (!problems.empty())
            throw YAML::RepresentationException(sharpness.Mark(), problems.front());
    }

    static float LoadCollisionCellSize(const YAML::Node& saved) {
        constexpr float NotANumber = 0.0f;

        if (IsMissing(saved))
            return ShapeGrid2D::UsualCellSize;

        float size = 0.0f;
        if (!YAML::convert<float>::decode(saved, size))
            size = NotANumber;

        const std::vector<std::string> problems = ShapeGrid2D::FindProblems(size);
        if (!problems.empty())
            throw YAML::RepresentationException(saved.Mark(), problems.front());

        return size;
    }

    static std::vector<std::string> FindProblems(const ProjectSettings& project) {
        std::vector<std::string> problems = project.Input.FindProblems();
        for (const std::vector<std::string>& more : { project.UI.FindProblems(), ShapeGrid2D::FindProblems(project.CollisionCellSize), Languages::FindProblems(project.Languages), Font::FindProblems(project.FontAtlasSize, project.FontSharpness) })
            problems.insert(problems.end(), more.begin(), more.end());

        return problems;
    }

    static void WarnAboutUnknownKeys(const std::filesystem::path& file, const YAML::Node& root) {
        for (const auto& entry : root) {
            std::string key = entry.first.as<std::string>();
            if (std::find(std::begin(s_ProjectKeys), std::end(s_ProjectKeys), key) == std::end(s_ProjectKeys))
                LOG_WRN("[Project] %s: %s isn't a setting, so it is ignored\n", file.u8string().c_str(), key.c_str());
        }
    }

    // False if the file couldn't be loaded again. The one that is there stays as it was.
    bool ProjectSettings::Save(const std::filesystem::path& file) const {
        std::vector<std::string> problems = FindProblems(*this);
        for (const std::string& problem : problems)
            LogError(file, problem);

        if (!problems.empty())
            return false;

        YAML::Node root;
        root[Str::Project] = FormatVersion;
        root[Str::Name] = Name;

        root[Str::AssetFolder] = AssetFolder.generic_u8string();
        root[Str::RawFolder] = RawFolder.generic_u8string();

        root[Str::WindowSize] = WindowSize;
        if (Icon.IsValid())
            root[Str::Icon] = Icon.ToString();

        if (StartScene.IsValid())
            root[Str::StartScene] = StartScene.ToString();

        if (!StartSave.empty())
            root[Str::StartSave] = StartSave;
        if (!PlayerFolder.empty())
            root[Str::PlayerFolder] = PlayerFolder;

        SaveIDs(file, root, Str::ActionSets, ActionSets);

        YAML::Node collision = SaveCollision(Collision);
        if (!collision.IsNull())
            root[Str::Collision] = collision;
        if (CollisionCellSize != ShapeGrid2D::UsualCellSize)
            root[Str::CollisionCellSize] = CollisionCellSize;

        YAML::Node input = SaveInputSettings(Input);
        if (!input.IsNull())
            root[Str::Input] = input;

        YAML::Node ui = SaveUISettings(UI);
        if (!ui.IsNull())
            root[Str::UI] = ui;

        if (!Languages.empty())
            root[Str::Languages] = SaveLanguages(Languages);

        SaveIDs(file, root, Str::FallbackFonts, FallbackFonts);

        if (FontAtlasSize != Font::UsualAtlasSize)
            root[Str::FontAtlasSize] = FontAtlasSize;
        if (FontSharpness != Font::UsualSharpness)
            root[Str::FontSharpness] = FontSharpness;

        YAML::Emitter out;
        out << root;

        return SaveFile(file, std::string(out.c_str()) + '\n');
    }

    std::optional<ProjectSettings> ProjectSettings::Load(const std::filesystem::path& file, std::string* problem) {
        std::string text;
        if (!LoadFile(file, text)) {
            if (problem)
                *problem = LogStr::CantOpen;
            return std::nullopt;
        }

        try {
            const YAML::Node root = YAML::Load(text);
            if (!root.IsMap() || !root[Str::Project])
                throw YAML::RepresentationException(YAML::Mark::null_mark(), LogStr::NotAProject);

            if (root[Str::Project].as<uint32_t>() > FormatVersion)
                throw YAML::RepresentationException(YAML::Mark::null_mark(), LogStr::TooNew);

            WarnAboutUnknownKeys(file, root);

            ProjectSettings project;
            project.Name = ReadRequired(root, Str::Name);

            project.AssetFolder = std::filesystem::u8path(ReadRequired(root, Str::AssetFolder));
            project.RawFolder = std::filesystem::u8path(ReadRequired(root, Str::RawFolder));

            project.WindowSize = root[Str::WindowSize].as<Vec2i>(project.WindowSize);
            project.Icon = ReadID(root[Str::Icon]);

            project.StartScene = ReadID(root[Str::StartScene]);
            project.StartSave = ReadTextOrThrow(root[Str::StartSave]);
            project.PlayerFolder = ReadTextOrThrow(root[Str::PlayerFolder]);

            for (const YAML::Node& set : root[Str::ActionSets])
                project.ActionSets.push_back(ReadID(set));

            if (root[Str::Collision])
                project.Collision = LoadCollision(root[Str::Collision]);

            project.CollisionCellSize = LoadCollisionCellSize(root[Str::CollisionCellSize]);

            if (root[Str::Input])
                project.Input = LoadInputSettings(root[Str::Input]);

            if (root[Str::UI])
                project.UI = LoadUISettings(root[Str::UI]);

            project.Languages = LoadLanguages(root[Str::Languages]);
            project.FallbackFonts = LoadFallbackFonts(root[Str::FallbackFonts]);
            LoadFontSettings(root, project);

            std::error_code error;
            project.Folder = std::filesystem::absolute(file, error).parent_path();

            return project;
        } catch (const YAML::Exception& error) {
            LogError(file, Describe(error));
            if (problem)
                *problem = Describe(error);
            return std::nullopt;
        }
    }

    ProjectSettings ProjectSettings::LoadOrExit(const std::string& builtInProjectPath) {
        const std::filesystem::path builtIn = std::filesystem::u8path(builtInProjectPath);
        const std::filesystem::path file = PackagedFiles::Find(builtIn.filename().u8string(), builtIn);

        std::string problem;
        if (std::optional<ProjectSettings> project = Load(file, &problem))
            return *project;

        std::error_code error;
        if (!std::filesystem::exists(file, error))
            problem += LogStr::BelongsBeside + PackagedFiles::GetProgramFolder().u8string();

        ErrorBox::Show(file.stem().u8string() + LogStr::CantStart, file.u8string() + "\n\n" + problem);
        std::exit(EXIT_FAILURE);
    }
}
