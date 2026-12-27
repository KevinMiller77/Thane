#include "AssetManager.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetHandle.h>
#include <Asset/AssetRegistry.h>
#include <Asset/AssetTypes.h>
#include <Asset/UnsavedLinks.h>
#include <Core/ThaneCommon.h>
#include <Dialogue/Dialogue.h>
#include <Storage/FieldsYAML.h>
#include <Storage/KnownVariables.h>
#include <Tables/Tables.h>
#include <Text/TextTable.h>
#include <Text/TextTables.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/UsedNames.h>

namespace Thane {
    namespace LocalFiles {
        constexpr char Folder[]    = ".thane";
        constexpr char Index[]     = "index";

        constexpr char GitIgnore[] = ".gitignore";
        constexpr char IgnoreAll[] = "*\n";
    }

    Str( Data );

    static constexpr char s_NotInFileNames[] = "/\\:*?\"<>|";

    LogStr( NeededByFile, ", needed by " );

    static constexpr const char* s_TypesReadAgain[] = { DataTable::TypeName, TextTable::TypeName, Dialogue::TypeName };

    struct ReadFile {
        Ref<Asset> LastGood;
        FileStamp Stamp;

        bool IsNewFromCode = false;
    };

    struct AssetManagerData {
        std::filesystem::path Folder;
        std::filesystem::path RawFolder;
        AssetRegistry Registry;

        std::unordered_map<GUID, std::weak_ptr<Asset>> Loaded;
        std::vector<std::string> FilesBeingRead;
        std::unordered_map<GUID, ReadFile> FilesToReadAgain;

        std::unordered_map<GUID, size_t> HashesSavedByCode;
        std::unordered_map<GUID, uint32_t> SaveCounts;
        std::unordered_set<GUID> BeingSaved;
        std::map<std::string, std::string> OwnersByPart;
        bool KeepsShippedFiles = false;
    };

    static AssetManagerData s_Data;

    static bool StaysInFolder(const std::filesystem::path& path) {
        if (path.empty() || path.has_root_path())
            return false;

        for (const std::filesystem::path& part : path) {
            bool isHiddenOrParent = part.u8string()[0] == '.';
            if (isHiddenOrParent)
                return false;
        }

        return true;
    }

    static bool IsAssetPath(const std::filesystem::path& path) {
        return StaysInFolder(path) && AssetFile::HasExtension(path);
    }

    static bool IsInFolder(const std::filesystem::path& path, const std::filesystem::path& folder) {
        std::filesystem::path relative = path.lexically_relative(folder);
        return !relative.empty() && *relative.begin() != "..";
    }

    // The rows of a table are made after its file was read, and their place has the file in it
    static std::string NeededBy() {
        const bool isInRow = s_SkipsBrokenFields && !s_LoadedField.empty();
        if (isInRow)
            return LogStr::NeededByFile + s_LoadedField;

        if (s_Data.FilesBeingRead.empty())
            return "";

        return LogStr::NeededByFile + s_Data.FilesBeingRead.back();
    }

    static std::optional<FileStamp> GetFileStamp(const std::filesystem::path& file) {
        std::error_code error;
        FileStamp stamp;

        stamp.Size = std::filesystem::file_size(file, error);
        if (error)
            return std::nullopt;

        stamp.Modified = std::filesystem::last_write_time(file, error).time_since_epoch().count();
        if (error)
            return std::nullopt;

        return stamp;
    }

    static bool IsReadAgain(const std::string& type) {
        return !s_Data.KeepsShippedFiles && std::find(std::begin(s_TypesReadAgain), std::end(s_TypesReadAgain), type) != std::end(s_TypesReadAgain);
    }

    // An editor on Windows can still have it
    static bool CanBeOpened(const std::filesystem::path& file) {
        return std::ifstream(file).is_open();
    }

    // The stamp is taken before, so a change while the file is read isn't missed. One that can't be opened yet is tried again
    static Ref<Asset> ReadEntry(const AssetEntry& entry) {
        const std::filesystem::path file = s_Data.Folder / std::filesystem::u8path(entry.Path);
        const FileStamp stamp = GetFileStamp(file).value_or(FileStamp());

        s_Data.FilesBeingRead.push_back(entry.Path);
        const Ref<Asset> asset = AssetFile::Load(file);
        s_Data.FilesBeingRead.pop_back();

        if (IsReadAgain(entry.Header.Type)) {
            ReadFile& read = s_Data.FilesToReadAgain[entry.Header.ID];
            read.Stamp = asset || CanBeOpened(file) ? stamp : FileStamp();
            if (asset)
                read.LastGood = asset;
        }

        return asset;
    }

    static Ref<Asset> LoadEntry(const AssetEntry& entry) {
        std::weak_ptr<Asset>& loaded = s_Data.Loaded[entry.Header.ID];
        if (Ref<Asset> asset = loaded.lock())
            return asset;

        const std::vector<std::string>& reading = s_Data.FilesBeingRead;
        if (std::find(reading.begin(), reading.end(), entry.Path) != reading.end()) {
            LOG_ERR("[Asset] %s links back to itself%s, so that link is left out\n", entry.Path.c_str(), NeededBy().c_str());
            return nullptr;
        }

        const Ref<Asset> asset = ReadEntry(entry);
        loaded = asset;

        return asset;
    }

    static bool CanBeSavedAt(const Asset& asset, const std::string& path) {
        if (s_Data.Folder.empty()) {
            LOG_ERR("[Asset] Open a project before saving %s\n", path.c_str());
            return false;
        }

        std::filesystem::path relative = std::filesystem::u8path(path).lexically_normal();
        if (!IsAssetPath(relative) || relative.extension() != asset.GetExtension()) {
            LOG_ERR("[Asset] %s isn't a path to a %s file inside the asset folder\n", path.c_str(), asset.GetExtension());
            return false;
        }

        return true;
    }

    static bool IsFreePlace(const AssetEntry& entry) {
        const AssetEntry* saved = s_Data.Registry.Find(entry.Header.ID);
        if (saved && saved->Path != entry.Path) {
            LOG_ERR("[Asset] Couldn't save %s, because the asset is already in %s\n", entry.Path.c_str(), saved->Path.c_str());
            return false;
        }

        const AssetEntry* sameName = s_Data.Registry.Find(entry.Header.Type, entry.Header.CodeName);
        if (sameName && sameName->Header.ID != entry.Header.ID) {
            LOG_ERR("[Asset] Couldn't save %s, because %s already has the code name %s\n", entry.Path.c_str(), sameName->Path.c_str(), entry.Header.CodeName.c_str());
            return false;
        }

        std::error_code error;
        if (!saved && std::filesystem::exists(s_Data.Folder / std::filesystem::u8path(entry.Path), error)) {
            LOG_ERR("[Asset] Couldn't save %s, because another file is there\n", entry.Path.c_str());
            return false;
        }

        return true;
    }

    static AssetEntry MakeEntry(const Asset& asset, const std::string& path) {
        return { { asset.GetTypeName(), asset.GetTypeVersion(), asset.GetID(), asset.GetCodeName(), asset.GetSourcePath() },
                 std::filesystem::u8path(path).lexically_normal().generic_u8string() };
    }

    static std::optional<AssetContent> GetContentWithSavedLinks(const Asset& asset, const std::string& path) {
        UnsavedLinks links;
        std::optional<AssetContent> content = AssetFile::GetContent(asset);
        for (const Ref<Asset>& linked : links.GetAssets())
            LOG_ERR("[Asset] Couldn't save %s, because it uses a %s without a file. Save that one first\n", path.c_str(), linked->GetTypeName());

        return links.GetAssets().empty() ? content : std::nullopt;
    }

    static AssetSaveResult SaveAsset(const Ref<Asset>& asset, const AssetContent& content, const AssetEntry& entry) {
        AssetSaveResult result = AssetFile::SaveIfChanged(*asset, content, s_Data.Folder / std::filesystem::u8path(entry.Path));
        if (result == AssetSaveResult::Failed)
            return result;

        if (result == AssetSaveResult::Written)
            s_Data.Registry.Add(entry);
        s_Data.Loaded[asset->GetID()] = asset;

        return result;
    }

    static size_t HashContent(const AssetContent& content) {
        std::string all = content.Text;
        for (const BinaryAssetChunk& chunk : content.Chunks)
            all.append(chunk.Name).append(chunk.Data.begin(), chunk.Data.end());

        return std::hash<std::string>()(all);
    }

    // Code makes its assets again on each run. They stay the same ones by taking the ID of the file they wrote
    static bool TakeSavedID(const Ref<Asset>& asset, const std::string& path) {
        if (s_Data.Registry.Find(asset->GetID()))
            return true;

        const AssetEntry* saved = s_Data.Registry.Find(asset->GetTypeName(), asset->GetCodeName());
        if (!saved && s_Data.KeepsShippedFiles) {
            LOG_ERR("[Asset] There is no %s. Start a Debug build once to make it\n", path.c_str());
            return false;
        }

        if (!saved) {
            GUID id = GUID::FromName(asset->GetTypeName(), asset->GetCodeName());
            if (!s_Data.Registry.Find(id))
                asset->SetID(id);

            return true;
        }

        bool isImported = saved->Path == path && !saved->Header.SourcePath.empty();
        if (isImported) {
            LOG_ERR("[Asset] Couldn't save %s, because it is imported from %s\n", path.c_str(), saved->Header.SourcePath.c_str());
            return false;
        }

        if (saved->Path == path)
            asset->SetID(saved->Header.ID);

        return true;
    }

    // One that is only kept to be read again isn't in use
    static bool IsDifferentOneInUse(const Ref<Asset>& asset, const AssetContent& content) {
        if (const auto read = s_Data.FilesToReadAgain.find(asset->GetID()); read != s_Data.FilesToReadAgain.end())
            read->second.LastGood.reset();

        auto saved = s_Data.HashesSavedByCode.find(asset->GetID());
        auto loaded = s_Data.Loaded.find(asset->GetID());
        Ref<Asset> other = loaded != s_Data.Loaded.end() ? loaded->second.lock() : nullptr;

        return saved != s_Data.HashesSavedByCode.end() && other && other != asset && saved->second != HashContent(content);
    }

    static std::optional<std::string> FindFieldWithLink(const YAML::Node& data, const std::string& id, const std::string& field = "") {
        if (data.IsScalar() && data.Scalar() == id)
            return field;

        for (const auto& item : data) {
            std::optional<std::string> found = data.IsMap() ? FindFieldWithLink(item.second, id, item.first.Scalar()) : FindFieldWithLink(item, id, field);
            if (found)
                return found;
        }

        return std::nullopt;
    }

    static void AddNamesOfSavedLinks(const YAML::Node& data, UsedNames& names) {
        if (data.IsScalar()) {
            if (const AssetEntry* linked = s_Data.Registry.Find(GUID::FromString(data.Scalar())))
                names.Add(linked->Header.CodeName);
        }

        for (const auto& item : data)
            AddNamesOfSavedLinks(data.IsMap() ? item.second : item, names);
    }

    static std::string RemoveCharactersNotForFiles(std::string name) {
        std::erase_if(name, [](char letter) { return (unsigned char)letter <= ' ' || std::string_view(s_NotInFileNames).find(letter) != std::string_view::npos; });
        return name;
    }

    static void ReplaceAll(std::string& text, const std::string& from, const std::string& to) {
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
            text.replace(at, from.size(), to);
    }

    static bool SaveFromCode(const Ref<Asset>& asset, const std::string& path, bool& isAnyWritten);

    static bool SavePart(const Ref<Asset>& part, const std::string& ownerPath, bool& isAnyWritten) {
        std::filesystem::path folder = std::filesystem::u8path(ownerPath).parent_path();
        std::string path = (folder / std::filesystem::u8path(part->GetCodeName() + part->GetExtension())).generic_u8string();

        std::string problem;
        if (s_Data.BeingSaved.count(part->GetID()) > 0)
            problem = " that links back to it";
        else if (part->CouldNotBeLoaded())
            problem = " that couldn't be loaded";
        else if (path == ownerPath)
            problem = " with the same name. Give that one another name";
        else if (const std::string& owner = s_Data.OwnersByPart.insert({ path, ownerPath }).first->second; owner != ownerPath)
            problem = " called " + part->GetCodeName() + ", and so does " + owner + ". Give one of them a name of its own";

        if (!problem.empty()) {
            LOG_ERR("[Asset] Couldn't save %s, because it uses a %s%s\n", ownerPath.c_str(), part->GetTypeName(), problem.c_str());
            return false;
        }

        return SaveFromCode(part, path, isAnyWritten);
    }

    // What an asset links to is saved beside it, such as PlayerMovesIdle for the sequence Idle of PlayerMoves
    static std::optional<AssetContent> SavePartsAndGetContent(const Asset& owner, const std::string& path, bool& isAnyWritten) {
        UnsavedLinks links;
        std::optional<AssetContent> content = AssetFile::GetContent(owner);
        if (!content || links.GetAssets().empty())
            return content;

        const YAML::Node data = YAML::Load(content->Text)[Str::Data];
        UsedNames names;
        names.Add(owner.GetCodeName());
        AddNamesOfSavedLinks(data, names);
        for (const Ref<Asset>& part : links.GetAssets())
            names.Add(part->GetCodeName());

        for (const Ref<Asset>& part : links.GetAssets()) {
            GUID ownID = part->GetID();
            std::string ownName = part->GetCodeName();
            if (ownName.empty()) {
                std::string field = FindFieldWithLink(data, ownID.ToString()).value_or(part->GetTypeName());
                part->SetCodeName(names.FindFree(RemoveCharactersNotForFiles(owner.GetCodeName() + field), part->GetTypeName()));
                names.Add(part->GetCodeName());
            }

            if (SavePart(part, path, isAnyWritten)) {
                ReplaceAll(content->Text, ownID.ToString(), part->GetID().ToString());
                continue;
            }

            part->SetCodeName(ownName);
            if (!s_Data.KeepsShippedFiles)
                return std::nullopt;
        }

        return content;
    }

    static bool SaveWithParts(const Ref<Asset>& asset, const std::string& path, bool& isAnyWritten) {
        if (!TakeSavedID(asset, path))
            return false;

        AssetEntry entry = MakeEntry(*asset, path);
        if (!IsFreePlace(entry))
            return false;

        s_Data.BeingSaved.insert(entry.Header.ID);
        std::optional<AssetContent> content = SavePartsAndGetContent(*asset, path, isAnyWritten);
        s_Data.BeingSaved.erase(entry.Header.ID);
        if (!content)
            return false;

        if (IsDifferentOneInUse(asset, *content)) {
            LOG_ERR("[Asset] Couldn't save %s, because a different %s was saved there and is still in use\n", path.c_str(), asset->GetTypeName());
            return false;
        }

        if (!s_Data.KeepsShippedFiles) {
            AssetSaveResult result = SaveAsset(asset, *content, entry);
            if (result == AssetSaveResult::Failed)
                return false;

            if (result == AssetSaveResult::Written) {
                LOG_INF("[Asset] Saved %s\n", path.c_str());
                isAnyWritten = true;
            }

            if (IsReadAgain(entry.Header.Type)) {
                const FileStamp stamp = GetFileStamp(s_Data.Folder / std::filesystem::u8path(path)).value_or(FileStamp());
                ReadFile& read = s_Data.FilesToReadAgain[entry.Header.ID];
                read = { asset, stamp, read.IsNewFromCode || result == AssetSaveResult::Written };
            }
        }

        s_Data.Loaded[asset->GetID()] = asset;
        s_Data.HashesSavedByCode[asset->GetID()] = HashContent(*content);
        s_Data.SaveCounts[asset->GetID()]++;

        return true;
    }

    static bool SaveFromCode(const Ref<Asset>& asset, const std::string& path, bool& isAnyWritten) {
        if (!CanBeSavedAt(*asset, path))
            return false;

        GUID ownID = asset->GetID();
        std::string ownName = asset->GetCodeName();

        std::filesystem::path relative = std::filesystem::u8path(path).lexically_normal();
        if (ownName.empty())
            asset->SetCodeName(relative.stem().u8string());

        if (SaveWithParts(asset, relative.generic_u8string(), isAnyWritten))
            return true;

        asset->SetID(ownID);
        asset->SetCodeName(ownName);

        return false;
    }

    static std::optional<FileStamp> GetFolderStamp(const std::filesystem::path& folder) {
        std::set<std::filesystem::path> files;

        std::error_code error;
        for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
            if (file->is_regular_file())
                files.insert(file->path());
        }

        if (error)
            return std::nullopt;

        FileStamp total;
        uint64_t mixed = 0;
        for (const std::filesystem::path& path : files) {
            FileStamp stamp = GetFileStamp(path).value_or(FileStamp());
            total.Size += stamp.Size;

            for (uint64_t part : { (uint64_t)std::hash<std::string>()(path.filename().u8string()), stamp.Size, (uint64_t)stamp.Modified })
                mixed = mixed * 31 + part;
        }
        total.Modified = (int64_t)mixed;

        return total;
    }

    static std::optional<FileStamp> GetStamp(const std::filesystem::path& source) {
        std::error_code error;
        return std::filesystem::is_directory(source, error) ? GetFolderStamp(source) : GetFileStamp(source);
    }

    static std::string NewAssetPath(const std::filesystem::path& source, const std::string& codeName) {
        std::filesystem::path name = std::filesystem::u8path(codeName + AssetExtensions::Thebble);
        std::filesystem::path folder = source.lexically_normal().lexically_relative(s_Data.RawFolder).parent_path();
        std::filesystem::path path = folder / name;

        return (IsAssetPath(path) ? path : name).generic_u8string();
    }

    static std::string PathInRawFolder(const std::filesystem::path& source) {
        std::filesystem::path file = source.lexically_normal();
        return IsInFolder(file, s_Data.RawFolder) ? file.lexically_relative(s_Data.RawFolder).generic_u8string() : "";
    }

    static bool ImportInto(const Ref<ImportedAsset>& asset, const std::filesystem::path& source, const FileStamp& stamp, std::string path) {
        if (!asset->Import(source))
            return false;

        if (!asset->NeedsGPU())
            asset->SetSourcePath(PathInRawFolder(source));

        if (asset->IsDirty()) {
            if (const AssetEntry* entry = s_Data.Registry.Find(asset->GetID()))
                path = entry->Path;
            else if (path.empty())
                path = NewAssetPath(source, asset->GetCodeName());

            if (!CanBeSavedAt(*asset, path) || !IsFreePlace(MakeEntry(*asset, path)))
                return false;

            std::optional<AssetContent> content = GetContentWithSavedLinks(*asset, path);
            if (!content || SaveAsset(asset, *content, MakeEntry(*asset, path)) == AssetSaveResult::Failed)
                return false;

            LOG_INF("[Asset] Imported %s into %s\n", source.u8string().c_str(), path.c_str());
        }

        s_Data.Registry.SetSourceStamp(asset->GetID(), stamp);

        return true;
    }

    static void ImportIfChanged(const std::string& type, const std::string& codeName, const std::string& sourcePath, const AssetEntry* entry) {
        std::filesystem::path source = s_Data.RawFolder / std::filesystem::u8path(sourcePath);
        std::optional<FileStamp> stamp = GetStamp(source);
        if (stamp)
            stamp->Path = sourcePath;

        if (!stamp) {
            if (!entry)
                LOG_ERR("[Asset] There is no %s called %s, and no %s to import it from\n", type.c_str(), codeName.c_str(), source.u8string().c_str());
            return;
        }

        if (entry && s_Data.Registry.GetSourceStamp(entry->Header.ID) == *stamp)
            return;

        Ref<ImportedAsset> asset = std::dynamic_pointer_cast<ImportedAsset>(entry ? LoadEntry(*entry) : AssetTypes::Create(type));
        if (!asset) {
            LOG_ERR("[Asset] Couldn't import %s\n", source.u8string().c_str());
            return;
        }

        asset->SetCodeName(codeName);
        ImportInto(asset, source, *stamp, "");
    }

    static bool CheckFolder() {
        size_t assetCount = 0;
        std::vector<std::string> otherFiles;

        for (const std::filesystem::path& file : ListVisibleFiles(s_Data.Folder)) {
            if (AssetFile::HasExtension(file))
                assetCount++;
            else
                otherFiles.push_back(file.lexically_relative(s_Data.Folder).generic_u8string());
        }

        std::string folder = s_Data.Folder.u8string(), rawFolder = s_Data.RawFolder.u8string();
        if (assetCount == 0 && !otherFiles.empty()) {
            LOG_ERR("[Asset] %s has %zu files that Thane didn't make, such as %s, so it isn't used. Move them to %s\n", folder.c_str(), otherFiles.size(), otherFiles[0].c_str(), rawFolder.c_str());
            return false;
        }

        for (const std::string& other : otherFiles)
            LOG_WRN("[Asset] %s isn't an asset. Move it from %s to %s\n", other.c_str(), folder.c_str(), rawFolder.c_str());

        return true;
    }

    static void ImportDeclared() {
        std::set<std::pair<std::string, std::string>> names;

        for (const AssetDeclaration* declared : AssetDeclaration::GetAll()) {
            if (names.insert({ declared->Type, declared->CodeName }).second)
                ImportIfChanged(declared->Type, declared->CodeName, declared->Source, s_Data.Registry.Find(declared->Type, declared->CodeName));
            else
                LOG_ERR("[Asset] Two handles declare a %s called %s. %s is ignored\n", declared->Type.c_str(), declared->CodeName.c_str(), declared->Source.c_str());
        }
    }

    static bool IsDeclared(const AssetEntry& entry) {
        const std::vector<const AssetDeclaration*>& all = AssetDeclaration::GetAll();
        return std::any_of(all.begin(), all.end(), [&](const AssetDeclaration* declared) {
            return declared->Type == entry.Header.Type && declared->CodeName == entry.Header.CodeName;
        });
    }

    static void ImportSourceIfChanged(const AssetEntry& entry) {
        const AssetHeader& header = entry.Header;
        bool isTypeKnown = AssetTypes::Create(header.Type) != nullptr;
        if (isTypeKnown && !header.SourcePath.empty() && !IsDeclared(entry))
            ImportIfChanged(header.Type, header.CodeName, header.SourcePath, &entry);
    }

    bool AssetManager::Open(const std::filesystem::path& project, const std::filesystem::path& rawFolder, const std::filesystem::path& assetFolder) {
        s_Data = {};
        TextTables::Forget();
        Tables::Forget();
        KnownVariables::Forget();

        std::error_code error;
        std::filesystem::path root = std::filesystem::canonical(project, error);
        if (error || !std::filesystem::is_directory(root, error)) {
            LOG_ERR("[Asset] There is no project folder at %s\n", project.u8string().c_str());
            return false;
        }

        std::string problem = FindFolderProblem(root, rawFolder, assetFolder);
        if (!problem.empty()) {
            LOG_ERR("[Asset] %s\n", problem.c_str());
            return false;
        }

        std::filesystem::path folder = (root / assetFolder).lexically_normal();
        std::filesystem::path raw = (root / rawFolder).lexically_normal();

        std::filesystem::create_directories(folder, error);
        if (error) {
            LOG_ERR("[Asset] Couldn't create %s: %s\n", folder.u8string().c_str(), error.message().c_str());
            return false;
        }

        s_Data.Folder = folder;
        s_Data.RawFolder = raw;

        if (!CheckFolder()) {
            s_Data = {};
            return false;
        }

        std::filesystem::path local = root / LocalFiles::Folder;
        if (!std::filesystem::exists(local / LocalFiles::GitIgnore, error))
            SaveFile(local / LocalFiles::GitIgnore, LocalFiles::IgnoreAll);

        s_Data.Registry.Scan(s_Data.Folder, local / LocalFiles::Index);
        ImportDeclared();
        for (const AssetEntry& entry : s_Data.Registry.GetAll())
            ImportSourceIfChanged(entry);
        s_Data.Registry.SaveIndex();

        return true;
    }

    std::string AssetManager::FindFolderProblem(const std::filesystem::path& project, const std::filesystem::path& rawFolder, const std::filesystem::path& assetFolder) {
        if (!StaysInFolder(assetFolder))
            return "The asset folder has to be a folder inside the project, without .. and without names that start with a dot, and \"" + assetFolder.u8string() + "\" isn't";

        std::filesystem::path folder = (project / assetFolder).lexically_normal();
        if (IsInFolder((project / rawFolder).lexically_normal(), folder))
            return "The raw folder can't be inside the asset folder " + folder.u8string();

        return "";
    }

    const std::filesystem::path& AssetManager::GetAssetFolder() {
        return s_Data.Folder;
    }

    const std::filesystem::path& AssetManager::GetRawFolder() {
        return s_Data.RawFolder;
    }

    std::vector<AssetEntry> AssetManager::GetAll() {
        return s_Data.Registry.GetAll();
    }

    Ref<Asset> AssetManager::Load(const AssetEntry& entry) {
        return LoadEntry(entry);
    }

    Ref<Asset> AssetManager::LoadByName(const std::string& type, const std::string& codeName) {
        if (const AssetEntry* entry = s_Data.Registry.Find(type, codeName))
            return LoadEntry(*entry);

        std::string closest = s_Data.Registry.ClosestCodeName(type, codeName);
        std::string hint = closest.empty() ? "" : ". The closest is " + closest;
        LOG_ERR("[Asset] No %s has the code name %s%s\n", type.c_str(), codeName.c_str(), hint.c_str());

        return nullptr;
    }

    Ref<Asset> AssetManager::LoadByID(const std::string& type, const GUID& id) {
        const AssetEntry* entry = s_Data.Registry.Find(id);
        if (!entry) {
            LOG_ERR("[Asset] No %s has the ID %s%s\n", type.c_str(), id.ToString().c_str(), NeededBy().c_str());
            return nullptr;
        }

        if (entry->Header.Type != type) {
            LOG_ERR("[Asset] %s is a %s, not a %s%s\n", entry->Path.c_str(), entry->Header.Type.c_str(), type.c_str(), NeededBy().c_str());
            return nullptr;
        }

        return LoadEntry(*entry);
    }

    bool AssetManager::Exists(const std::string& type, const std::string& codeName) {
        return s_Data.Registry.Find(type, codeName) != nullptr;
    }

    bool AssetManager::Exists(const std::string& type, const GUID& id) {
        const AssetEntry* entry = s_Data.Registry.Find(id);
        return entry && entry->Header.Type == type;
    }

    bool AssetManager::Save(const Ref<Asset>& asset, const std::string& path) {
        bool isAnyWritten = false;
        bool isSaved = SaveFromCode(asset, path, isAnyWritten);
        if (isAnyWritten)
            s_Data.Registry.SaveIndex();

        return isSaved;
    }

    void AssetManager::MarkAsNotLoaded(Asset& asset) {
        asset.MarkAsNotLoaded();
    }

    void AssetManager::KeepShippedFiles() {
        s_Data.KeepsShippedFiles = true;
        s_Data.FilesToReadAgain.clear();
    }

    // True if there is a new one, also from code, whose own object stays. Of a broken file the last good one stays, until the file changes again
    static bool ReadChangedOf(const std::string& type) {
        bool isAnyNew = false;
        for (const AssetEntry& entry : s_Data.Registry.GetAll()) {
            const GUID& id = entry.Header.ID;
            if (entry.Header.Type != type || !s_Data.FilesToReadAgain.contains(id))
                continue;

            const std::optional<FileStamp> stamp = GetFileStamp(s_Data.Folder / std::filesystem::u8path(entry.Path));
            const bool isNewFromCode = std::exchange(s_Data.FilesToReadAgain[id].IsNewFromCode, false);
            if (!stamp || *stamp == s_Data.FilesToReadAgain[id].Stamp) {
                isAnyNew |= isNewFromCode;
                continue;
            }

            if (const Ref<Asset> asset = ReadEntry(entry)) {
                LOG_INF("[Asset] Read %s again\n", entry.Path.c_str());
                s_Data.Loaded[id] = asset;
                isAnyNew = true;
            } else if (s_Data.FilesToReadAgain[id].LastGood) {
                LOG_ERR("[Asset] %s is broken now, so the game goes on with the one from before\n", entry.Path.c_str());
            }
        }

        return isAnyNew;
    }

    // Dialogues are last, because they are checked against the variables that a table lists
    void AssetManager::ReadChangedFiles() {
        if (ReadChangedOf(DataTable::TypeName)) {
            Tables::ReadAgain();
            KnownVariables::Forget();
        }

        if (ReadChangedOf(TextTable::TypeName))
            TextTables::Forget();

        ReadChangedOf(Dialogue::TypeName);
    }

    bool AssetManager::HasFile(const Asset& asset) {
        return s_Data.Registry.Find(asset.GetID()) && s_Data.BeingSaved.count(asset.GetID()) == 0;
    }

    // Since the project was opened. Who couldn't load an asset sees by it that there is another one now
    uint32_t AssetManager::CountSaves(const GUID& id) {
        auto count = s_Data.SaveCounts.find(id);
        return count != s_Data.SaveCounts.end() ? count->second : 0;
    }

    bool AssetManager::Copy(const std::string& from, const std::string& to) {
        std::filesystem::path source = s_Data.Folder / std::filesystem::u8path(from);
        std::filesystem::path relative = std::filesystem::u8path(to).lexically_normal();
        std::filesystem::path target = s_Data.Folder / relative;

        std::optional<AssetHeader> header = AssetFile::ReadHeader(source);
        if (!header)
            return false;

        if (!IsAssetPath(relative) || relative.extension() != source.extension()) {
            LOG_ERR("[Asset] %s isn't a path to a %s file inside the asset folder\n", to.c_str(), source.extension().u8string().c_str());
            return false;
        }

        std::error_code error;
        if (std::filesystem::exists(target, error)) {
            std::optional<AssetHeader> existing = AssetFile::ReadHeader(target);
            bool isCopyWithoutID = existing && existing->ID == header->ID && !std::filesystem::equivalent(source, target, error);
            if (!isCopyWithoutID) {
                LOG_ERR("[Asset] Couldn't copy %s to %s, because another file is there\n", from.c_str(), to.c_str());
                return false;
            }

            source = target;
        }

        std::string codeName = relative.stem().u8string();
        const AssetEntry* sameName = s_Data.Registry.Find(header->Type, codeName);
        if (!header->CodeName.empty() && sameName) {
            LOG_ERR("[Asset] Couldn't copy %s to %s, because %s already has the code name %s\n", from.c_str(), to.c_str(), sameName->Path.c_str(), codeName.c_str());
            return false;
        }

        if (!AssetFile::Copy(source, target, codeName))
            return false;

        s_Data.Registry.Add({ *AssetFile::ReadHeader(target), relative.generic_u8string() });
        s_Data.Registry.SaveIndex();

        return true;
    }

    bool AssetManager::Import(const Ref<ImportedAsset>& asset, const std::filesystem::path& source, const std::string& path) {
        std::error_code error;
        std::filesystem::path file = std::filesystem::weakly_canonical(source, error);

        std::optional<FileStamp> stamp = GetStamp(file);
        if (!stamp) {
            LOG_ERR("[Asset] There is no %s to import\n", source.u8string().c_str());
            return false;
        }
        stamp->Path = file.lexically_proximate(s_Data.RawFolder).generic_u8string();

        if (!ImportInto(asset, file, *stamp, path))
            return false;

        s_Data.Registry.SaveIndex();

        return true;
    }

    std::filesystem::path AssetManager::GetSource(const GUID& id) {
        const AssetEntry* entry = s_Data.Registry.Find(id);
        bool isInRawFolder = entry && !entry->Header.SourcePath.empty();

        std::string source = isInRawFolder ? entry->Header.SourcePath : s_Data.Registry.GetSourceStamp(id).Path;
        return source.empty() ? std::filesystem::path() : (s_Data.RawFolder / std::filesystem::u8path(source)).lexically_normal();
    }

    // A game registers its own types after the project is open
    void AssetManager::ImportChangedSources(const std::string& type) {
        if (s_Data.Folder.empty())
            return;

        for (const AssetEntry& entry : s_Data.Registry.GetAll()) {
            if (entry.Header.Type == type)
                ImportSourceIfChanged(entry);
        }

        s_Data.Registry.SaveIndex();
    }
}
