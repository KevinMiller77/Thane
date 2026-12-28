#include "Flipbook.h"

#include <algorithm>
#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Asset/TextureAsset.h>
#include <Core/ThaneCommon.h>
#include <Graphics/Image.h>
#include <Math/MathYAML.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    static constexpr char s_PictureExtension[] = ".png";

    Str( Pivot         );
    Str( PixelsPerUnit );

    Str( Frames        );

    Str( Picture       );
    Str( Sprite        );
    Str( TileSet       );
    Str( Tile          );

    Str( HoldTicks     );
    Str( Colliders     );

    LogStr( Frame, "frame " );
    LogStr( Comma, ", " );

    static bool HasOtherSize(const FlipbookPicture& first, const FlipbookPicture& second) {
        if (first.File == second.File)
            return false;

        Image before = Image::Decode(first.File), after = Image::Decode(second.File);
        return before.Width != after.Width || before.Height != after.Height;
    }

    static void AddToList(std::string& list, const std::string& name) {
        list += (list.empty() ? "" : LogStr::Comma) + name;
    }

    void Flipbook::WarnAboutShapes(const std::vector<FlipbookFrame>& imported) const {
        std::string gone, resized;
        for (size_t i = 0; i < m_Frames.size(); i++) {
            const FlipbookFrame& old = m_Frames[i];
            auto found = std::find_if(imported.begin(), imported.end(), [&](const FlipbookFrame& frame) { return frame.Picture.Name == old.Picture.Name; });

            bool isGone = found == imported.end();
            if (isGone && !old.Colliders.empty())
                AddToList(gone, old.Picture.Name.empty() ? LogStr::Frame + std::to_string(i) : old.Picture.Name);

            bool hasShapes = !old.Colliders.empty() || !m_CollidersOfAll.empty();
            if (!isGone && hasShapes && HasOtherSize(old.Picture, found->Picture))
                AddToList(resized, old.Picture.Name);
        }

        if (!gone.empty())
            LOG_WRN("[Flipbook] %s was imported again without %s, so the shapes drawn there are gone\n", GetCodeNameOrID().c_str(), gone.c_str());
        if (!resized.empty())
            LOG_WRN("[Flipbook] %s was imported again with another size of %s. The shapes there are where they were\n", GetCodeNameOrID().c_str(), resized.c_str());
    }

    // In the order of their names, with numbers by their size, so walk_2 comes before walk_10
    bool Flipbook::Import(const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> paths;

        std::error_code error;
        for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
            if (ToLowercase(file->path().extension().u8string()) == s_PictureExtension)
                paths.push_back(file->path());
        }

        if (error || paths.empty()) {
            LOG_ERR("[Flipbook] There are no %s files in %s\n", s_PictureExtension, folder.u8string().c_str());
            return false;
        }

        std::sort(paths.begin(), paths.end(), [](const std::filesystem::path& a, const std::filesystem::path& b) { return ComesBeforeByNumber(a.filename().u8string(), b.filename().u8string()); });

        std::vector<FlipbookFrame> frames;
        for (const std::filesystem::path& path : paths) {
            FlipbookFrame frame;
            frame.Picture.Name = path.filename().u8string();

            if (!LoadFile(path, frame.Picture.File) || !Image::Decode(frame.Picture.File).Loaded) {
                LOG_ERR("[Flipbook] %s isn't a picture\n", path.u8string().c_str());
                return false;
            }

            for (const FlipbookFrame& old : m_Frames) {
                if (old.Picture.Name != frame.Picture.Name)
                    continue;

                frame.HoldTicks = old.HoldTicks;
                frame.Colliders = old.Colliders;
            }

            frames.push_back(std::move(frame));
        }

        bool isSame = std::equal(frames.begin(), frames.end(), m_Frames.begin(), m_Frames.end(), [](const FlipbookFrame& a, const FlipbookFrame& b) {
            return a.Picture.Name == b.Picture.Name && a.Picture.File == b.Picture.File;
        });
        if (isSame)
            return true;

        WarnAboutShapes(frames);
        m_Frames = std::move(frames);
        m_ShownFrames.clear();
        MarkDirty();

        return true;
    }

    void Flipbook::AddFrame(FlipbookFrame frame, uint32_t holdTicks) {
        frame.HoldTicks = std::max(holdTicks, 1u);
        m_Frames.push_back(std::move(frame));
        MarkDirty();
    }

    void Flipbook::AddFrame(const Ref<Sprite>& sprite, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Sprite = sprite;
        AddFrame(std::move(frame), holdTicks);
    }

    void Flipbook::AddFrame(const Ref<TileSet>& tiles, uint32_t tile, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Tiles = tiles;
        frame.Tile = tile;
        AddFrame(std::move(frame), holdTicks);
    }

    void Flipbook::AddFrame(const Ref<Texture2D>& texture, uint32_t holdTicks) {
        FlipbookFrame frame;
        frame.Texture = texture;
        AddFrame(std::move(frame), holdTicks);

        if (!m_CollidersOfAll.empty())
            ReportPlainTextures(std::to_string(m_Frames.size() - 1));
    }

    void Flipbook::ReportPlainTextures(const std::string& frames) const {
        LOG_ERR("[Flipbook] %s can't have shapes on these frames, because they are plain textures: %s. Make them from a Sprite\n", GetCodeNameOrID().c_str(), frames.c_str());
    }

    void Flipbook::SetHoldTicks(uint32_t frame, uint32_t holdTicks) {
        if (frame >= m_Frames.size()) {
            LOG_ERR("[Flipbook] %s has %zu frames, counted from 0, so frame %u can't be held for %u ticks\n", GetCodeNameOrID().c_str(), m_Frames.size(), frame, holdTicks);
            return;
        }

        m_Frames[frame].HoldTicks = std::max(holdTicks, 1u);
        MarkDirty();
    }

    void Flipbook::AddCollider(uint32_t frame, const Collider2D& collider) {
        if (frame >= m_Frames.size()) {
            LOG_ERR("[Flipbook] %s has %zu frames, counted from 0, so frame %u can't get the shape %s\n", GetCodeNameOrID().c_str(), m_Frames.size(), frame, collider.Name.c_str());
            return;
        }

        if (m_Frames[frame].Texture) {
            ReportPlainTextures(std::to_string(frame));
            return;
        }

        Collider2D::AddTo(m_Frames[frame].Colliders, collider, GetCodeNameOrID() + LogStr::Comma + LogStr::Frame + std::to_string(frame));
        m_ShownFrames.clear();
        MarkDirty();
    }

    void Flipbook::AddColliderToAll(const Collider2D& collider) {
        std::string plain;
        for (size_t i = 0; i < m_Frames.size(); i++) {
            if (m_Frames[i].Texture)
                AddToList(plain, std::to_string(i));
        }
        if (!plain.empty())
            ReportPlainTextures(plain);

        Collider2D::AddTo(m_CollidersOfAll, collider, GetCodeNameOrID());
        m_ShownFrames.clear();
        MarkDirty();
    }

    // Only the frame's own. Those of its Sprite and those for all are still there
    void Flipbook::ClearColliders(uint32_t frame) {
        if (frame >= m_Frames.size()) {
            LOG_ERR("[Flipbook] %s has %zu frames, counted from 0, so frame %u has no shapes to clear\n", GetCodeNameOrID().c_str(), m_Frames.size(), frame);
            return;
        }

        m_Frames[frame].Colliders.clear();
        m_ShownFrames.clear();
        MarkDirty();
    }

    void Flipbook::ClearCollidersOfAll() {
        m_CollidersOfAll.clear();
        m_ShownFrames.clear();
        MarkDirty();
    }

    // For its pictures and tiles. A frame made from a Sprite keeps its own
    void Flipbook::SetPivot(const Vec2f& pivot) {
        m_Pivot = pivot;
        m_ShownFrames.clear();
        MarkDirty();
    }

    // For its pictures. A frame made from a Sprite keeps its own, and a tile is always one unit wide
    void Flipbook::SetPixelsPerUnit(float pixels) {
        if (!std::isfinite(pixels) || pixels <= 0.0f) {
            LOG_ERR("[Flipbook] %s can't have %.3f pixels per unit. It has to be above 0, so it keeps %.3f\n", GetCodeNameOrID().c_str(), pixels, m_PixelsPerUnit);
            return;
        }

        m_PixelsPerUnit = pixels;
        m_ShownFrames.clear();
        MarkDirty();
    }

    Ref<Sprite> Flipbook::CreatePictureSprite(const FlipbookFrame& frame) const {
        Ref<TextureAsset> picture = CreateRef<TextureAsset>();
        picture->SetFile(frame.Picture.File);

        Ref<Sprite> sprite = Sprite::Create(picture);
        sprite->SetPixelsPerUnit(m_PixelsPerUnit);
        if (m_Pivot)
            sprite->SetPivot(*m_Pivot);

        return sprite;
    }

    static void AddMissing(std::vector<Collider2D>& colliders, const std::vector<Collider2D>& added) {
        for (const Collider2D& collider : added) {
            bool isThere = std::any_of(colliders.begin(), colliders.end(), [&](const Collider2D& other) { return other.Name == collider.Name && other.Tag == collider.Tag; });
            if (!isThere)
                colliders.push_back(collider);
        }
    }

    // One for each name and tag: the frame's own before the Sprite's, and that before the one for all
    std::vector<Collider2D> Flipbook::GetShownColliders(const FlipbookFrame& frame, const Sprite& sprite) const {
        std::vector<Collider2D> shown = frame.Colliders;
        AddMissing(shown, sprite.GetColliders());
        AddMissing(shown, m_CollidersOfAll);

        return shown;
    }

    static uint32_t GetSourceVersion(const FlipbookFrame& frame) {
        if (frame.Tiles.Get())
            return frame.Tiles.Get()->GetVersion();

        return frame.Sprite.Get() ? frame.Sprite.Get()->GetVersion() : 0;
    }

    Ref<Sprite> Flipbook::CreateTileSprite(const FlipbookFrame& frame) const {
        Ref<Sprite> sprite = frame.Tiles.Get()->CreateSprite(frame.Tile);
        if (sprite && m_Pivot)
            sprite->SetPivot(*m_Pivot);

        return sprite;
    }

    Ref<Sprite> Flipbook::FindOrCreateSprite(const FlipbookFrame& frame) const {
        if (!frame.Picture.File.empty())
            return CreatePictureSprite(frame);

        return frame.Tiles.Get() ? CreateTileSprite(frame) : frame.Sprite.Get();
    }

    void Flipbook::ReportMissingTile(uint32_t index) const {
        const FlipbookFrame& frame = m_Frames[index];
        LOG_ERR("[Flipbook] %s has no picture in frame %u, because it is made from tile %u, and its tile set has %u tiles, counted from 0\n", GetCodeNameOrID().c_str(), index, frame.Tile, frame.Tiles.Get()->GetTileCount());
    }

    // With the shapes of this flipbook on it, so whoever asks a Sprite for its shapes finds them. That there is none is remembered too, until the tile set changes
    const Ref<Sprite>& Flipbook::GetSprite(uint32_t index) const {
        const FlipbookFrame& frame = m_Frames[index];
        m_ShownFrames.resize(m_Frames.size());

        std::optional<ShownFrame>& shown = m_ShownFrames[index];
        if (shown && shown->SourceVersion == GetSourceVersion(frame))
            return shown->Sprite;

        shown = { FindOrCreateSprite(frame), GetSourceVersion(frame) };
        if (!shown->Sprite && frame.Tiles.Get())
            ReportMissingTile(index);

        bool hasOwnShapes = !frame.Colliders.empty() || !m_CollidersOfAll.empty();
        if (shown->Sprite && hasOwnShapes)
            shown->Sprite = shown->Sprite->CopyWithColliders(GetShownColliders(frame, *shown->Sprite));

        return shown->Sprite;
    }

    // Doesn't load a picture that has none
    bool Flipbook::HasShapes(uint32_t index) const {
        const FlipbookFrame& frame = m_Frames[index];
        if (!frame.Picture.File.empty())
            return !frame.Colliders.empty() || !m_CollidersOfAll.empty();

        const Ref<Sprite>& sprite = GetSprite(index);

        return sprite && !sprite->GetColliders().empty();
    }

    // Empty for a frame whose tile isn't there
    const Ref<Texture2D>& Flipbook::GetTexture(uint32_t index) const {
        const Ref<Sprite>& sprite = GetSprite(index);
        return sprite ? sprite->GetTexture() : m_Frames[index].Texture;
    }

    uint32_t Flipbook::GetTickCount() const {
        uint32_t ticks = 0;
        for (const FlipbookFrame& frame : m_Frames)
            ticks += frame.HoldTicks;

        return ticks;
    }

    uint32_t Flipbook::GetFrameIndexAt(int64_t tick, bool loop) const {
        if (m_Frames.empty())
            return 0;

        int64_t count = GetTickCount();
        tick = loop ? ((tick % count) + count) % count : std::clamp<int64_t>(tick, 0, count - 1);

        uint32_t index = 0;
        while (tick >= m_Frames[index].HoldTicks)
            tick -= m_Frames[index++].HoldTicks;

        return index;
    }

    void Flipbook::Serialize(YAML::Node& data) const {
        if (m_Pivot)
            data[Str::Pivot] = *m_Pivot;
        data[Str::PixelsPerUnit] = m_PixelsPerUnit;

        if (!m_CollidersOfAll.empty())
            data[Str::Colliders] = m_CollidersOfAll;

        for (const FlipbookFrame& frame : m_Frames) {
            YAML::Node saved;

            if (frame.Sprite.GetID().IsValid()) {
                saved[Str::Sprite] = frame.Sprite;
            } else if (frame.Tiles.GetID().IsValid()) {
                saved[Str::TileSet] = frame.Tiles;
                saved[Str::Tile] = frame.Tile;
            } else if (!frame.Picture.File.empty()) {
                saved[Str::Picture] = frame.Picture.Name;
            } else {
                LOG_ERR("[Flipbook] %s has a frame made from a plain texture, so the frame isn't saved\n", GetCodeName().c_str());
                continue;
            }

            if (frame.HoldTicks != 1)
                saved[Str::HoldTicks] = frame.HoldTicks;
            if (!frame.Colliders.empty())
                saved[Str::Colliders] = frame.Colliders;

            data[Str::Frames].push_back(saved);
        }
    }

    bool Flipbook::Deserialize(const YAML::Node& data, uint32_t version) {
        m_PixelsPerUnit = data[Str::PixelsPerUnit].as<float>(m_PixelsPerUnit);
        if (!(m_PixelsPerUnit > 0.0f))
            return false;

        if (data[Str::Pivot])
            m_Pivot = data[Str::Pivot].as<Vec2f>();

        if (data[Str::Colliders])
            m_CollidersOfAll = data[Str::Colliders].as<std::vector<Collider2D>>();

        for (const YAML::Node& saved : data[Str::Frames]) {
            FlipbookFrame frame;
            frame.HoldTicks = saved[Str::HoldTicks].as<uint32_t>(1);
            if (frame.HoldTicks == 0)
                return false;

            if (saved[Str::Colliders])
                frame.Colliders = saved[Str::Colliders].as<std::vector<Collider2D>>();

            if (saved[Str::Sprite]) {
                frame.Sprite = saved[Str::Sprite].as<AssetRef<Sprite>>();
            } else if (saved[Str::TileSet]) {
                frame.Tiles = saved[Str::TileSet].as<AssetRef<TileSet>>();
                frame.Tile = saved[Str::Tile].as<uint32_t>();
            } else {
                frame.Picture.Name = saved[Str::Picture].as<std::string>();
            }

            m_Frames.push_back(std::move(frame));
        }

        return true;
    }

    void Flipbook::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        for (const FlipbookFrame& frame : m_Frames) {
            if (!frame.Picture.File.empty())
                chunks.push_back({ frame.Picture.Name, frame.Picture.File });
        }
    }

    bool Flipbook::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (FlipbookFrame& frame : m_Frames) {
            for (BinaryAssetChunk& chunk : chunks) {
                if (chunk.Name == frame.Picture.Name)
                    frame.Picture.File = std::move(chunk.Data);
            }

            if (!frame.Picture.Name.empty() && frame.Picture.File.empty())
                return false;
        }

        return true;
    }
}
