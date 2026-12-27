#include "AssetFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetTypes.h>
#include <Asset/BinaryAssetFile.h>
#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Thebble     );
    Str( Type        );
    Str( TypeVersion );

    Str( Id          );
    Str( CodeName    );
    Str( SourcePath  );

    Str( Data        );

    LogStr( QuotesHint, ". A text with \": \" in it, one between { and } with a ? [ or { in it, or one that begins with a sign such as { [ * or ', needs quotes around it" );

    namespace GitMergeMarkers {
        constexpr char Ours[]   = "<<<<<<< ";
        constexpr char Theirs[] = ">>>>>>> ";
    }

    static constexpr double s_RoundingTolerance = 0.00001;
    static constexpr char s_FractionCharacters[] = ".eE";

    static constexpr char s_GitLFSPointer[] = "version https://git-lfs";

    static bool StartsWith(const std::string& text, const std::string& start) {
        return text.compare(0, start.size(), start) == 0;
    }

    static bool StartsWithKey(const std::string& line, const char* key) {
        return StartsWith(line, std::string(key) + ':');
    }

    static void LogError(const std::filesystem::path& path, const std::string& problem) {
        LOG_ERR("[Asset] %s: %s\n", path.u8string().c_str(), problem.c_str());
    }

    static std::optional<std::string> ReadText(std::istream& file, const std::filesystem::path& path, bool headerOnly) {
        std::string text, line;

        while (std::getline(file, line)) {
            if (text.empty() && StartsWith(line, s_GitLFSPointer)) {
                LogError(path, "hasn't been downloaded from Git LFS. Run `git lfs pull`");
                return std::nullopt;
            }

            if (text.empty() && !StartsWithKey(line, Str::Thebble)) {
                LogError(path, "isn't an asset file");
                return std::nullopt;
            }

            if (StartsWith(line, GitMergeMarkers::Ours) || StartsWith(line, GitMergeMarkers::Theirs)) {
                LogError(path, "has an unfinished git merge in it");
                return std::nullopt;
            }

            if (headerOnly && StartsWithKey(line, Str::Data))
                break;

            text += line + '\n';
        }

        if (text.empty()) {
            LogError(path, "is empty");
            return std::nullopt;
        }

        return text;
    }

    static std::optional<std::string> ReadThebble(const std::filesystem::path& path, std::vector<BinaryAssetChunk>* chunks) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            LogError(path, "couldn't be opened");
            return std::nullopt;
        }

        if (!BinaryAssetFile::IsBinary(file))
            return ReadText(file, path, !chunks);

        std::string yaml;
        if (!BinaryAssetFile::Read(file, yaml, chunks)) {
            LogError(path, "is broken, or was saved by a newer version of Thane");
            return std::nullopt;
        }

        std::istringstream text(yaml);
        return ReadText(text, path, !chunks);
    }

    static std::string DescribeWithHint(const YAML::Exception& error) {
        const bool isWrittenWrong = dynamic_cast<const YAML::ParserException*>(&error) != nullptr;
        return error.what() + std::string(isWrittenWrong ? LogStr::QuotesHint : "");
    }

    static std::optional<AssetHeader> ParseHeader(const YAML::Node& root, const std::filesystem::path& path) {
        uint32_t format = root[Str::Thebble].as<uint32_t>();
        if (format > AssetFile::FormatVersion) {
            LogError(path, "was saved by a newer version of Thane");
            return std::nullopt;
        }

        AssetHeader header;
        header.Type = root[Str::Type].as<std::string>();
        header.TypeVersion = root[Str::TypeVersion].as<uint32_t>();
        header.ID = GUID::FromString(root[Str::Id].as<std::string>());
        header.CodeName = ReadText(root[Str::CodeName]);
        header.SourcePath = ReadText(root[Str::SourcePath]);

        if (!header.ID.IsValid()) {
            LogError(path, "has a broken ID");
            return std::nullopt;
        }

        return header;
    }

    static std::optional<std::string> WriteText(const YAML::Node& root, const std::filesystem::path& path) {
        YAML::Emitter out;
        out << root;
        if (!out.good()) {
            LogError(path, "couldn't be saved: " + out.GetLastError());
            return std::nullopt;
        }

        return std::string(out.c_str()) + '\n';
    }

    static bool WriteThebble(const std::filesystem::path& path, const AssetContent& content) {
        return SaveFile(path, content.Chunks.empty() ? content.Text : BinaryAssetFile::Write(content.Text, content.Chunks));
    }

    static bool IsRoundedDifferently(const YAML::Node& one, const YAML::Node& other) {
        bool hasFraction = (one.Scalar() + other.Scalar()).find_first_of(s_FractionCharacters) != std::string::npos;

        double first = 0.0, second = 0.0;
        if (!hasFraction || !YAML::convert<double>::decode(one, first) || !YAML::convert<double>::decode(other, second))
            return false;

        bool isTextThatLooksLikeNumbers = first == second;
        return !isTextThatLooksLikeNumbers && std::abs(first - second) <= s_RoundingTolerance * std::max(std::abs(first), std::abs(second));
    }

    // 3 and "3" are different values of a text. Quotes around any other word change nothing
    static bool IsNumberInQuotes(const YAML::Node& one, const YAML::Node& other) {
        double number = 0.0;
        return IsMarkedAsText(one) != IsMarkedAsText(other) && YAML::convert<double>::decode(one, number);
    }

    static bool IsSameData(const YAML::Node& one, const YAML::Node& other) {
        if (one.Type() != other.Type() || one.size() != other.size())
            return false;

        if (one.IsScalar())
            return !IsNumberInQuotes(one, other) && (one.Scalar() == other.Scalar() || IsRoundedDifferently(one, other));

        if (one.IsSequence())
            return std::equal(one.begin(), one.end(), other.begin(), [](const auto& item, const auto& otherItem) { return IsSameData(item, otherItem); });

        return !one.IsMap() || std::all_of(one.begin(), one.end(), [&](const auto& field) {
            const YAML::Node otherField = other[field.first.Scalar()];
            return otherField && IsSameData(field.second, otherField);
        });
    }

    template<typename HasSameOrder>
    static bool IsSameAsFile(const AssetContent& content, const std::filesystem::path& path, const HasSameOrder& hasSameOrder) {
        std::vector<BinaryAssetChunk> saved;
        std::optional<std::string> text = ReadThebble(path, &saved);
        bool hasSameChunks = text && std::equal(content.Chunks.begin(), content.Chunks.end(), saved.begin(), saved.end(), [](const BinaryAssetChunk& one, const BinaryAssetChunk& other) {
            return one.Name == other.Name && one.Data == other.Data;
        });
        if (!hasSameChunks)
            return false;

        try {
            const YAML::Node root = YAML::Load(content.Text), savedRoot = YAML::Load(*text);
            return IsSameData(root, savedRoot) && hasSameOrder(root[Str::Data], savedRoot[Str::Data]);
        } catch (const YAML::Exception& error) {
            LogError(path, error.what());
            return false;
        }
    }

    bool AssetFile::HasExtension(const std::filesystem::path& path) {
        return path.extension() == AssetExtensions::Thebble || path.extension() == AssetExtensions::Thicket;
    }

    std::optional<AssetContent> AssetFile::GetContent(const Asset& asset) {
        const std::filesystem::path name = std::filesystem::u8path(asset.GetCodeNameOrID());
        const std::string problem = asset.FindSaveProblem();
        if (!problem.empty()) {
            LogError(name, "can't be saved: " + problem);
            return std::nullopt;
        }

        YAML::Node data(YAML::NodeType::Map);
        asset.Serialize(data);

        YAML::Node root;
        root[Str::Thebble] = FormatVersion;
        root[Str::Type] = asset.GetTypeName();
        root[Str::Id] = asset.GetID().ToString();
        if (!asset.GetCodeName().empty())
            root[Str::CodeName] = asset.GetCodeName();
        if (!asset.GetSourcePath().empty())
            root[Str::SourcePath] = asset.GetSourcePath();
        root[Str::TypeVersion] = asset.GetTypeVersion();
        root[Str::Data] = data;

        std::optional<std::string> text = WriteText(root, name);
        if (!text)
            return std::nullopt;

        AssetContent content { *text, {} };
        asset.SerializeChunks(content.Chunks);

        return content;
    }

    bool AssetFile::Save(Asset& asset, const std::filesystem::path& path) {
        asset.m_FilePath = path;

        std::optional<AssetContent> content = GetContent(asset);
        if (!content || !WriteThebble(path, *content))
            return false;

        asset.m_Dirty = false;

        return true;
    }

    AssetSaveResult AssetFile::SaveIfChanged(Asset& asset, const AssetContent& content, const std::filesystem::path& path) {
        asset.m_FilePath = path;

        std::error_code error;
        bool isUnchanged = std::filesystem::exists(path, error) && IsSameAsFile(content, path, [&](const YAML::Node& data, const YAML::Node& other) { return asset.HasSameOrder(data, other); });
        if (!isUnchanged && !WriteThebble(path, content))
            return AssetSaveResult::Failed;

        asset.m_Dirty = false;

        return isUnchanged ? AssetSaveResult::Unchanged : AssetSaveResult::Written;
    }

    Ref<Asset> AssetFile::Load(const std::filesystem::path& path) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(path, &chunks);
        if (!text)
            return nullptr;

        try {
            YAML::Node root = YAML::Load(*text);
            std::optional<AssetHeader> header = ParseHeader(root, path);
            if (!header)
                return nullptr;

            Ref<Asset> asset = AssetTypes::Create(header->Type);
            if (!asset) {
                LogError(path, "has the unknown type " + header->Type);
                return nullptr;
            }

            if (header->TypeVersion > asset->GetTypeVersion()) {
                LogError(path, "holds a newer version of " + header->Type);
                return nullptr;
            }

            asset->m_FilePath = path;

            OtherFileScope scope;
            if (!asset->Deserialize(root[Str::Data], header->TypeVersion) ||
                !asset->DeserializeChunks(std::move(chunks), header->TypeVersion)) {
                LogError(path, "has data that isn't a valid " + header->Type);
                return nullptr;
            }

            asset->m_ID = header->ID;
            asset->m_CodeName = header->CodeName;
            asset->m_SourcePath = header->SourcePath;
            asset->m_Dirty = false;

            return asset;
        } catch (const YAML::Exception& error) {
            LogError(path, DescribeWithHint(error));
            return nullptr;
        }
    }

    std::optional<AssetHeader> AssetFile::ReadHeader(const std::filesystem::path& path) {
        std::optional<std::string> text = ReadThebble(path, nullptr);
        if (!text)
            return std::nullopt;

        try {
            return ParseHeader(YAML::Load(*text), path);
        } catch (const YAML::Exception& error) {
            LogError(path, DescribeWithHint(error));
            return std::nullopt;
        }
    }

    bool AssetFile::ReadData(const std::filesystem::path& path, YAML::Node& data) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(path, &chunks);
        if (!text)
            return false;

        try {
            data.reset(YAML::Load(*text)[Str::Data]);
            return true;
        } catch (const YAML::Exception& error) {
            LogError(path, DescribeWithHint(error));
            return false;
        }
    }

    bool AssetFile::Copy(const std::filesystem::path& from, const std::filesystem::path& to, const std::string& codeName) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(from, &chunks);
        if (!text)
            return false;

        try {
            YAML::Node root = YAML::Load(*text);
            if (!ParseHeader(root, from))
                return false;

            root[Str::Id] = GUID::Generate().ToString();
            if (root[Str::CodeName])
                root[Str::CodeName] = codeName;

            std::optional<std::string> copy = WriteText(root, to);
            return copy && WriteThebble(to, { *copy, chunks });
        } catch (const YAML::Exception& error) {
            LogError(from, DescribeWithHint(error));
            return false;
        }
    }
}
