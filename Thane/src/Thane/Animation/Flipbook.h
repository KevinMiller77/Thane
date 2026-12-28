#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Asset/AssetRef.h>
#include <Asset/ImportedAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TileSet.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Graphics/Texture.h>

namespace Thane {
    struct FlipbookPicture {
        std::string Name;
        std::vector<uint8_t> File;
    };

    struct FlipbookFrame {
        FlipbookPicture Picture;
        AssetRef<Thane::Sprite> Sprite;
        AssetRef<TileSet> Tiles;
        uint32_t Tile = 0;

        Ref<Texture2D> Texture;

        uint32_t HoldTicks = 1;

        std::vector<Collider2D> Colliders;
    };

    class Flipbook : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Flipbook";
        const char* GetTypeName() const override { return TypeName; }

        // Every .png in the folder, sorted by name
        bool Import(const std::filesystem::path& folder) override;

        void AddFrame(const Ref<Sprite>& sprite, uint32_t holdTicks = 1);
        void AddFrame(const Ref<TileSet>& tiles, uint32_t tile, uint32_t holdTicks = 1);
        void AddFrame(const Ref<Texture2D>& texture, uint32_t holdTicks = 1);

        void SetHoldTicks(uint32_t frame, uint32_t holdTicks);

        void AddCollider(uint32_t frame, const Collider2D& collider);
        void AddColliderToAll(const Collider2D& collider);
        void ClearColliders(uint32_t frame);
        void ClearCollidersOfAll();

        void SetPivot(const Vec2f& pivot);
        void SetPixelsPerUnit(float pixels);

        uint32_t GetFrameCount() const { return (uint32_t)m_Frames.size(); }
        const FlipbookFrame& GetFrame(uint32_t index) const { return m_Frames[index]; }
        const Ref<Sprite>& GetSprite(uint32_t index) const;
        const Ref<Texture2D>& GetTexture(uint32_t index) const;

        uint32_t GetTickCount() const;
        uint32_t GetFrameIndexAt(int64_t tick, bool loop) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override;
        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override;

    THANE_INTERNAL:
        bool HasShapes(uint32_t index) const;

    private:
        struct ShownFrame {
            Ref<Thane::Sprite> Sprite;
            uint32_t SourceVersion = 0;
        };

        void AddFrame(FlipbookFrame frame, uint32_t holdTicks);

        void WarnAboutShapes(const std::vector<FlipbookFrame>& imported) const;
        void ReportPlainTextures(const std::string& frames) const;
        void ReportMissingTile(uint32_t index) const;

        Ref<Sprite> CreatePictureSprite(const FlipbookFrame& frame) const;
        Ref<Sprite> CreateTileSprite(const FlipbookFrame& frame) const;
        Ref<Sprite> FindOrCreateSprite(const FlipbookFrame& frame) const;
        std::vector<Collider2D> GetShownColliders(const FlipbookFrame& frame, const Thane::Sprite& sprite) const;

        std::optional<Vec2f> m_Pivot;
        float m_PixelsPerUnit = Sprite::DefaultPixelsPerUnit;

        std::vector<Collider2D> m_CollidersOfAll;

        std::vector<FlipbookFrame> m_Frames;
        mutable std::vector<std::optional<ShownFrame>> m_ShownFrames;
    };
}
