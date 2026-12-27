#include "ProjectCheck.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Actions/ActionSet.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetRegistry.h>
#include <Asset/FileMistakes.h>
#include <Asset/FontAsset.h>
#include <Asset/ShaderAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Asset/TileSet.h>
#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogue.h>
#include <Graphics/Image.h>
#include <Graphics/Material.h>
#include <Prompts/InputPrompts.h>
#include <Prompts/PromptSet.h>
#include <Scene/ComponentTypes.h>
#include <Scene/SceneAsset.h>
#include <Storage/FieldsYAML.h>
#include <Tables/DataTable.h>
#include <Text/Text.h>
#include <Text/TextTable.h>
#include <UI/UIStyle.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Id       );

    Str( Entities   );
    Str( Components );
    Str( Children   );
    Str( EntryPoint );
    Str( IsDefault  );
    Str( Persistent );
    Str( Keep       );
    Str( Forget     );

    Str( Points   );
    Str( Row      );
    Str( Rows     );
    Str( Tag      );

    Str( Text     );
    Str( RichText );

    Str( Texture  );
    Str( CellSize );
    Str( Cells    );

    Str( Enlarged );
    Str( Border   );
    Str( Middle   );

    Str( Looks );

    LogStr( TileSetNeeds, "a TileSize above zero, and no Margin, Spacing or Tile below zero" );
    LogStr( SpriteNeeds,  "PixelsPerUnit above zero, a Region with a size, and no side of the Border below zero" );

    LogStr( OrDidYouMean, ". Or did you mean {" );
    LogStr( EndOfGuess,   "}?" );

    LogStr( ProjectIcon,  "The project's icon" );
    LogStr( ProjectScene,   "The project's start scene" );
    LogStr( ProjectSet,     "A set in the project's ActionSets" );
    LogStr( ProjectPrompts, "A set in the project's Prompts" );
    LogStr( ProjectFont,    "A font in the project's FallbackFonts" );
    LogStr( ProjectUIStyle, "The Style of the project's UI" );

    static constexpr const char* s_ShaderExtensions[] = { ShaderExtensions::Metal, ShaderExtensions::OpenGL };

    class ErrorCounter {
    public:
        ErrorCounter() {
            m_Sink = Log::AddSink([this](LogLevel level, const char*) { m_Count += level == LogLevel::Error; }, false);
        }

        ~ErrorCounter() { Log::RemoveSink(m_Sink); }

        size_t Get() const { return m_Count; }

    private:
        uint32_t m_Sink = 0;
        size_t m_Count = 0;
    };

    using PictureSizes = std::map<GUID, Vec2f>;

    static void FindLinks(const YAML::Node& node, std::set<GUID>& links) {
        if (node.IsScalar()) {
            GUID id = GUID::FromString(node.Scalar());
            if (id.IsValid())
                links.insert(id);
        }

        if (node.IsSequence()) {
            for (const YAML::Node& item : node)
                FindLinks(item, links);
        }

        if (node.IsMap()) {
            for (const auto& entry : node) {
                if (entry.first.Scalar() != Str::Id)
                    FindLinks(entry.second, links);
            }
        }
    }

    static void FindShapeTags(const YAML::Node& node, std::set<std::string>& tags) {
        if (node.IsMap() && node[Str::Points] && node[Str::Tag] && node[Str::Tag].IsScalar())
            tags.insert(node[Str::Tag].Scalar());

        for (const auto& item : node)
            FindShapeTags(node.IsMap() ? item.second : item, tags);
    }

    static void CheckMaterial(const AssetEntry& material, const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        std::set<GUID> links;
        FindLinks(data, links);

        for (const GUID& id : links) {
            const AssetEntry* entry = registry.Find(id);
            if (!entry || entry->Header.Type != ShaderAsset::TypeName)
                continue;

            Ref<ShaderAsset> shader = AssetFile::Load<ShaderAsset>(folder / std::filesystem::u8path(entry->Path));
            if (!shader)
                continue;

            for (const char* extension : s_ShaderExtensions) {
                const ShaderVersion* version = shader->FindVersion(extension);
                if (!version)
                    continue;

                for (const std::string& problem : Material::FindProblems(data, version->Parameters))
                    LOG_ERR("[Check] %s doesn't fit %s (%s): %s\n", material.Path.c_str(), entry->Path.c_str(), extension, problem.c_str());
            }
        }
    }

    static void VisitComponents(const YAML::Node& entities, const char* name, const std::function<void(const YAML::Node&)>& visit) {
        if (!entities || !entities.IsSequence())
            return;

        for (const YAML::Node& entity : entities) {
            if (!entity.IsMap())
                continue;

            const YAML::Node components = entity[Str::Components];
            if (components && components.IsMap() && components[name])
                visit(components[name]);

            VisitComponents(entity[Str::Children], name, visit);
        }
    }

    // Broken where the game would find it broken. The names count only in a rich text
    static std::vector<NameInText> FindTextPrompts(const YAML::Node& component, const std::string& path) {
        try {
            Text text;
            text.Load(component[Str::Text]);

            const bool isRichText = component[Str::RichText] && component[Str::RichText].as<bool>();
            return isRichText ? text.FindNamesWithoutValue() : std::vector<NameInText>();
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Check] %s: a text is broken: %s\n", path.c_str(), error.what());
            return {};
        }
    }

    static void ReportUnknownPrompt(const std::string& name, const std::vector<std::string>& values, const std::string& path, const std::vector<std::string>& actions) {
        if (actions.empty()) {
            const std::string closest = FindClosest(name, values);
            const std::string hint = closest.empty() ? "" : LogStr::OrDidYouMean + closest + LogStr::EndOfGuess;
            LOG_WRN("[Check] %s: a text has {%s}, and no action set in the asset folder has it. That is fine if the game makes its actions in code%s\n", path.c_str(), name.c_str(), hint.c_str());
            return;
        }

        std::vector<std::string> known = actions;
        known.insert(known.end(), values.begin(), values.end());
        LOG_ERR("[Check] %s: a text has {%s}, which is no value, action or input. Did you mean {%s}?\n", path.c_str(), name.c_str(), InputPrompts::FindSimilarName(name, known).c_str());
    }

    static void CheckTextPrompts(const std::filesystem::path& folder, const AssetRegistry& registry, const std::vector<std::string>& actions) {
        for (const AssetEntry& entry : registry.GetAll()) {
            YAML::Node data;
            if (entry.Header.Type != SceneAsset::TypeName || !AssetFile::ReadData(folder / std::filesystem::u8path(entry.Path), data) || !data.IsMap())
                continue;

            const auto isPrompt = [&](const std::string& name) { return InputCode::FromName(name).IsKnown() || std::find(actions.begin(), actions.end(), name) != actions.end(); };

            std::set<std::string> reported;
            VisitComponents(data[Str::Entities], Str::Text, [&](const YAML::Node& component) {
                for (const NameInText& found : FindTextPrompts(component, entry.Path)) {
                    if (isPrompt(found.NameWithDigits))
                        continue;

                    const std::string& name = isPrompt(found.Name) ? found.NameWithDigits : found.Name;
                    if (reported.insert(name).second)
                        ReportUnknownPrompt(name, found.ValuesBeside, entry.Path, actions);
                }
            });
        }
    }

    static void FindComponentNames(const YAML::Node& entities, std::set<std::string>& names) {
        if (!entities || !entities.IsSequence())
            return;

        for (const YAML::Node& entity : entities) {
            if (!entity.IsMap())
                continue;

            const YAML::Node components = entity[Str::Components];
            if (components && components.IsMap()) {
                for (const auto& component : components)
                    names.insert(ReadText(component.first));
            }

            FindComponentNames(entity[Str::Children], names);
        }
    }

    // The game registers components of its own, and they are only known here if a scene has one
    static void CheckKeptComponents(const std::filesystem::path& folder, const std::vector<AssetEntry>& assets) {
        std::map<std::string, YAML::Node> entitiesByPath;
        std::set<std::string> names;

        ComponentTypes::RegisterEngineTypes();
        for (const ComponentType& type : ComponentTypes::GetAll())
            names.insert(type.Name);

        for (const AssetEntry& entry : assets) {
            YAML::Node data;
            if (entry.Header.Type != SceneAsset::TypeName || !AssetFile::ReadData(folder / std::filesystem::u8path(entry.Path), data) || !data.IsMap())
                continue;

            entitiesByPath[entry.Path] = data[Str::Entities];
            FindComponentNames(data[Str::Entities], names);
        }

        std::set<std::pair<std::string, std::string>> reported;
        const std::vector<std::string> known(names.begin(), names.end());
        for (const auto& [path, entities] : entitiesByPath) {
            VisitComponents(entities, Str::Persistent, [&, &path = path](const YAML::Node& persistent) {
                for (const char* word : { Str::Keep, Str::Forget }) {
                    const YAML::Node chosen = persistent.IsMap() ? persistent[word] : YAML::Node();
                    for (const YAML::Node& component : chosen) {
                        const std::string name = ReadText(component);
                        if (!names.contains(name) && reported.insert({ path, name }).second)
                            LOG_WRN("[Check] %s: %s has %s, and neither the engine nor a scene has such a component. That is fine if the game registers it%s\n", path.c_str(), word, name.c_str(), SuggestClosest(name, known).c_str());
                    }
                }
            });
        }
    }

    static Ref<TextureAsset> LoadSheet(const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        if (!data.IsMap() || !data[Str::Texture] || !data[Str::Texture].IsScalar())
            return nullptr;

        const AssetEntry* entry = registry.Find(GUID::FromString(data[Str::Texture].Scalar()));
        bool isTexture = entry && entry->Header.Type == TextureAsset::TypeName;
        return isTexture ? AssetFile::Load<TextureAsset>(folder / std::filesystem::u8path(entry->Path)) : nullptr;
    }

    static void CheckPromptSet(const AssetEntry& asset, const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        int cellSize = data.IsMap() ? data[Str::CellSize].as<int>(0) : 0;
        Ref<TextureAsset> sheet = LoadSheet(data, folder, registry);
        if (cellSize <= 0 || !sheet || !data[Str::Cells] || !data[Str::Cells].IsMap()) {
            LOG_ERR("[Check] %s needs a Texture, a CellSize above zero, and Cells like Key.E: [4, 0]\n", asset.Path.c_str());
            return;
        }

        Ref<PromptSet> set = PromptSet::Create(sheet, cellSize);
        for (const auto& cell : data[Str::Cells]) {
            std::string name = cell.first.Scalar();
            InputCode input = InputCode::FromName(name);
            if (!input.IsKnown())
                LOG_ERR("[Check] %s: %s isn't an input. Did you mean %s?\n", asset.Path.c_str(), name.c_str(), InputCode::FindSimilarName(name).c_str());

            std::optional<PromptCell> place = PromptSet::ReadCell(cell.second);
            if (place)
                set->SetCell(input, *place);
            if (!place || !set->GetRegion(input))
                LOG_ERR("[Check] %s: %s needs a column and a row inside the sheet, like [4, 0], or [4, 0, 2] for a wide key\n", asset.Path.c_str(), name.c_str());
        }
    }

    // Following a link needs an open project, so the link to the texture is left out. What is no link stays, and is refused.
    static bool ReadWithoutTexture(Asset& read, const AssetEntry& asset, const YAML::Node& data, const char* needs) {
        if (asset.Header.TypeVersion > read.GetTypeVersion()) {
            LOG_ERR("[Check] %s holds a newer version of %s\n", asset.Path.c_str(), read.GetTypeName());
            return false;
        }

        if (!data.IsMap() && !data.IsNull()) {
            LOG_ERR("[Check] %s can't be read: its Data has no fields\n", asset.Path.c_str());
            return false;
        }

        YAML::Node withoutLink;
        for (const auto& entry : data) {
            bool isLink = entry.first.Scalar() == Str::Texture && (entry.second.IsScalar() || entry.second.IsNull());
            withoutLink[entry.first] = isLink ? YAML::Node(YAML::Null) : entry.second;
        }

        try {
            if (read.Deserialize(withoutLink, asset.Header.TypeVersion))
                return true;

            LOG_ERR("[Check] %s needs %s\n", asset.Path.c_str(), needs);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Check] %s can't be read: %s\n", asset.Path.c_str(), error.what());
        }

        return false;
    }

    static void CheckTileSet(const AssetEntry& asset, const YAML::Node& data, const std::filesystem::path& folder, const AssetRegistry& registry) {
        if (!LoadSheet(data, folder, registry)) {
            LOG_ERR("[Check] %s needs a Texture\n", asset.Path.c_str());
            return;
        }

        TileSet tileSet;
        ReadWithoutTexture(tileSet, asset, data, LogStr::TileSetNeeds);
    }

    template<typename T>
    static bool CheckEnumWord(const AssetEntry& asset, const char* field, const YAML::Node& saved) {
        const EnumNames<T>& names = GetEnumNames<T>();

        T value {};
        int number = 0;
        if (!saved || FindByName(names, saved.Scalar(), value) || (YAML::convert<int>::decode(saved, number) && names.contains((T)number)))
            return true;

        std::vector<std::string> words;
        for (const auto& [known, word] : names)
            words.push_back(word);

        LOG_ERR("[Check] %s: %s can't be %s. Did you mean %s?\n", asset.Path.c_str(), field, saved.Scalar().c_str(), FindClosest(saved.Scalar(), words).c_str());
        return false;
    }

    static void CheckTexture(const AssetEntry& asset, const YAML::Node& data, const std::filesystem::path& folder, PictureSizes& pictureSizes) {
        Ref<TextureAsset> texture = AssetFile::Load<TextureAsset>(folder / std::filesystem::u8path(asset.Path));
        if (!texture)
            return;

        CheckEnumWord<Enlarged>(asset, Str::Enlarged, data[Str::Enlarged]);

        Image picture = Image::Decode(texture->GetFile());
        if (picture.Loaded)
            pictureSizes[asset.Header.ID] = Vec2f((float)picture.Width, (float)picture.Height);
        else
            LOG_WRN("[Check] The problem above is in %s\n", asset.Path.c_str());
    }

    static void CheckBorder(const AssetEntry& asset, const YAML::Node& data, const std::optional<Vec2f>& shownSize) {
        if (!data || !CheckEnumWord<BorderMiddle>(asset, Str::Middle, data[Str::Middle]))
            return;

        SpriteBorder border;
        LoadValue(data, border);

        if (shownSize && !border.LeavesMiddle(*shownSize))
            LOG_ERR("[Check] The Border of %s leaves nothing of its picture in the middle. The picture is %.0f x %.0f\n", asset.Path.c_str(), shownSize->X, shownSize->Y);
    }

    static void CheckSprite(const AssetEntry& asset, const YAML::Node& data, const AssetRegistry& registry, const PictureSizes& pictureSizes) {
        Sprite sprite;
        if (!ReadWithoutTexture(sprite, asset, data, LogStr::SpriteNeeds))
            return;

        const YAML::Node link = data[Str::Texture];
        const GUID textureID = GUID::FromString(link.Scalar());
        const AssetEntry* texture = registry.Find(textureID);
        bool isMissing = textureID.IsValid() && !texture;
        bool isTexture = texture && texture->Header.Type == TextureAsset::TypeName;
        if (!link.IsNull() && !isMissing && !isTexture)
            LOG_ERR("[Check] %s: Texture has to be the ID of a %s, and %s isn't one\n", asset.Path.c_str(), TextureAsset::TypeName, link.Scalar().c_str());

        std::optional<Vec2f> shownSize;
        if (auto found = pictureSizes.find(textureID); found != pictureSizes.end())
            shownSize = found->second;

        if (const std::optional<Recti>& region = sprite.GetRegion()) {
            if (shownSize && !region->IsInside((int)shownSize->X, (int)shownSize->Y))
                LOG_ERR("[Check] The Region of %s is outside its picture, which is %.0f x %.0f\n", asset.Path.c_str(), shownSize->X, shownSize->Y);

            shownSize = Vec2f((float)region->Width, (float)region->Height);
        }

        CheckBorder(asset, data[Str::Border], shownSize);
    }

    // Only its form. Loading it would load its sprites too, from a project that isn't open
    static void CheckUIStyle(const AssetEntry& asset, const YAML::Node& data) {
        const YAML::Node looks = data.IsMap() ? data[Str::Looks] : YAML::Node();
        if (looks && !looks.IsNull() && !looks.IsMap()) {
            LOG_ERR("[Check] The Looks of %s have to be names with a look after each, so the game can't use the style\n", asset.Path.c_str());
            return;
        }

        for (const auto& look : looks) {
            if (!look.second.IsNull() && !look.second.IsMap())
                LOG_ERR("[Check] A look of %s isn't used, because it isn't a list of fields (line %d)\n", asset.Path.c_str(), look.second.Mark().line + 1);
        }
    }

    static size_t CountDefaultEntryPoints(const YAML::Node& entities) {
        size_t count = 0;
        VisitComponents(entities, Str::EntryPoint, [&](const YAML::Node& entryPoint) {
            count += entryPoint.IsMap() && entryPoint[Str::IsDefault].as<bool>(false);
        });

        return count;
    }

    // False if it can't be read at all, so that nothing reads it again and reports it twice
    static bool CheckAsset(const AssetEntry& asset, const std::filesystem::path& folder, const AssetRegistry& registry, const CollisionTags& collision, PictureSizes& pictureSizes) {
        YAML::Node data;
        if (!AssetFile::ReadData(folder / std::filesystem::u8path(asset.Path), data))
            return false;

        std::set<GUID> links;
        FindLinks(data, links);
        for (const GUID& link : links) {
            if (!registry.Find(link))
                LOG_ERR("[Check] %s needs an asset that is missing, with the ID %s\n", asset.Path.c_str(), link.ToString().c_str());
        }

        const bool canHoldShapes = asset.Header.Type != DataTable::TypeName && asset.Header.Type != Dialogue::TypeName;
        std::set<std::string> tags;
        if (canHoldShapes)
            FindShapeTags(data, tags);

        for (const std::string& tag : tags)
            collision.FindOrReport(tag, asset.Path);

        if (asset.Header.Type == Material::TypeName)
            CheckMaterial(asset, data, folder, registry);

        bool isScene = asset.Header.Type == SceneAsset::TypeName && AssetFile::Load<SceneAsset>(folder / std::filesystem::u8path(asset.Path));
        if (isScene && CountDefaultEntryPoints(data[Str::Entities]) > 1)
            LOG_ERR("[Check] %s has more than one default entry point\n", asset.Path.c_str());

        if (asset.Header.Type == PromptSet::TypeName)
            CheckPromptSet(asset, data, folder, registry);

        if (asset.Header.Type == TileSet::TypeName)
            CheckTileSet(asset, data, folder, registry);

        if (asset.Header.Type == TextureAsset::TypeName)
            CheckTexture(asset, data, folder, pictureSizes);

        if (asset.Header.Type == Sprite::TypeName)
            CheckSprite(asset, data, registry, pictureSizes);

        if (asset.Header.Type == TextTable::TypeName)
            AssetFile::Load<TextTable>(folder / std::filesystem::u8path(asset.Path));

        if (asset.Header.Type == UIStyle::TypeName)
            CheckUIStyle(asset, data);

        return true;
    }

    static void CheckProjectLink(const char* what, const GUID& id, const char* type, const AssetRegistry& registry) {
        const AssetEntry* entry = registry.Find(id);
        if (id.IsValid() && (!entry || entry->Header.Type != type))
            LOG_ERR("[Check] %s should be a %s, but no %s has the ID %s\n", what, type, type, id.ToString().c_str());
    }

    static void CheckFallbackFont(const GUID& id, const std::filesystem::path& folder, const AssetRegistry& registry) {
        CheckProjectLink(LogStr::ProjectFont, id, FontAsset::TypeName, registry);

        const AssetEntry* entry = registry.Find(id);
        if (entry && entry->Header.Type == FontAsset::TypeName)
            AssetFile::Load<FontAsset>(folder / std::filesystem::u8path(entry->Path));
    }

    static bool HasGamepadInput(const Action& action) {
        return std::any_of(action.Inputs.begin(), action.Inputs.end(), [](const ActionInput& input) {
            return input.Codes.front().Device == InputCode::DeviceKind::Gamepad;
        });
    }

    static std::vector<std::string> CheckActionSets(const std::filesystem::path& folder, const AssetRegistry& registry) {
        std::map<std::string, ActionKind> kinds;

        for (const AssetEntry& entry : registry.GetAll()) {
            if (entry.Header.Type != ActionSet::TypeName)
                continue;

            Ref<ActionSet> set = AssetFile::Load<ActionSet>(folder / std::filesystem::u8path(entry.Path));
            if (!set)
                continue;

            for (const Action& action : set->GetActions()) {
                ActionKind kind = kinds.insert({ action.Name, action.Kind }).first->second;
                if (kind != action.Kind)
                    LOG_ERR("[Check] The kind of %s is %s in %s, but %s in another set\n", action.Name.c_str(), ActionKindNames.at(action.Kind).c_str(), entry.Path.c_str(), ActionKindNames.at(kind).c_str());

                if (!HasGamepadInput(action))
                    LOG_WRN("[Check] No gamepad can reach %s in %s\n", action.Name.c_str(), entry.Path.c_str());
            }
        }

        std::vector<std::string> names;
        for (const auto& [name, kind] : kinds)
            names.push_back(name);

        return names;
    }

    static void CheckDataTables(const std::filesystem::path& folder, const AssetRegistry& registry) {
        std::map<std::pair<std::string, std::string>, std::string> pathsByRow;

        for (const AssetEntry& entry : registry.GetAll()) {
            if (entry.Header.Type != DataTable::TypeName)
                continue;

            YAML::Node data;
            const std::filesystem::path path = folder / std::filesystem::u8path(entry.Path);
            if (!AssetFile::Load<DataTable>(path) || !AssetFile::ReadData(path, data) || !data.IsMap())
                continue;

            const std::string type = ReadText(FindFirstWithValue(data, Str::Row));
            for (const auto& row : FindFirstWithValue(data, Str::Rows)) {
                const std::string id = ReadText(row.first);
                const bool isReportedAlready = type.empty() || id.empty();
                if (isReportedAlready)
                    continue;

                const auto [first, isNew] = pathsByRow.insert({ { type, id }, entry.Path });
                if (!isNew && first->second != entry.Path)
                    LOG_ERR("[Check] The %s %s is in %s and again in %s. The first one is used\n", type.c_str(), id.c_str(), first->second.c_str(), entry.Path.c_str());
            }
        }
    }

    static void ScanFolder(const std::filesystem::path& folder, AssetRegistry& registry) {
        for (const std::filesystem::path& file : ListVisibleFiles(folder)) {
            if (!AssetFile::HasExtension(file))
                LOG_ERR("[Check] %s isn't an asset. Move it out of the asset folder\n", file.lexically_relative(folder).generic_u8string().c_str());
        }

        registry.Scan(folder, {});
    }

    size_t CountProblems(const ProjectSettings& project) {
        ErrorCounter errors;

        std::string problem = AssetManager::FindFolderProblem(project.Folder, project.RawFolder, project.AssetFolder);
        if (!problem.empty()) {
            LOG_ERR("[Check] %s\n", problem.c_str());
            return errors.Get();
        }

        AssetRegistry registry;

        std::error_code error;
        std::filesystem::path folder = project.Folder / project.AssetFolder;
        if (std::filesystem::exists(folder, error))
            ScanFolder(folder, registry);

        CheckProjectLink(LogStr::ProjectIcon, project.Icon, TextureAsset::TypeName, registry);
        CheckProjectLink(LogStr::ProjectScene, project.StartScene, SceneAsset::TypeName, registry);
        if (!project.StartScene.IsValid())
            LOG_WRN("[Check] The project has no start scene. That is fine if the game sets it in code\n");

        for (const GUID& set : project.ActionSets)
            CheckProjectLink(LogStr::ProjectSet, set, ActionSet::TypeName, registry);

        CheckProjectLink(LogStr::ProjectPrompts, project.Input.KeyboardPrompts, PromptSet::TypeName, registry);
        for (const auto& [kind, set] : project.Input.GamepadPrompts)
            CheckProjectLink(LogStr::ProjectPrompts, set, PromptSet::TypeName, registry);

        CheckProjectLink(LogStr::ProjectUIStyle, project.UI.Style.GetID(), UIStyle::TypeName, registry);

        for (const GUID& font : project.FallbackFonts)
            CheckFallbackFont(font, folder, registry);

        std::vector<AssetEntry> texturesFirst = registry.GetAll();
        std::stable_partition(texturesFirst.begin(), texturesFirst.end(), [](const AssetEntry& asset) { return asset.Header.Type == TextureAsset::TypeName; });

        PictureSizes pictureSizes;
        std::vector<AssetEntry> readable;
        for (const AssetEntry& asset : texturesFirst) {
            if (CheckAsset(asset, folder, registry, project.Collision, pictureSizes))
                readable.push_back(asset);
        }

        CheckDataTables(folder, registry);
        CheckKeptComponents(folder, readable);

        std::vector<std::string> actions = CheckActionSets(folder, registry);
        CheckTextPrompts(folder, registry, actions);

        return errors.Get();
    }
}
