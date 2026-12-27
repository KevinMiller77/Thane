#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

#include <Scene/Components.h>
#include <Scene/Entity.h>
#include <Scene/PersistentComponent.h>
#include <Storage/Storage.h>
#include <Utils/GUID.h>
#include <Utils/UsedNames.h>

namespace Thane {
    class Scene;

    struct ComponentType;

    class RememberedEntities {
    public:
        RememberedEntities(Scene& scene, const std::string& sceneName);
        ~RememberedEntities();

        RememberedEntities(const RememberedEntities&) = delete;
        RememberedEntities& operator=(const RememberedEntities&) = delete;

        std::vector<Entity> RestoreEntities();
        void EndBuilding();

        void GiveBackToNew();
        void Store();
        void StoreKnown();

    private:
        using ComponentData = std::map<std::string, YAML::Node>;

        struct Remembered {
            Thane::Entity Entity;
            GUID ID;
            std::string Key;
            bool IsAdded;
            bool HasFreedName = false;
            std::string NameElsewhere;

            std::optional<std::string> BuiltIn;
            StorageHome BuiltHome;
            uint32_t BuilderResetCount = 0;

            bool BecameLater = false;
            std::string BuiltName;
            ComponentData Built;

            std::map<StorageHome, std::set<std::string>> Held;

            Thane::Entity KeptParent;
        };

        struct BuiltEntity {
            entt::entity Parent;
            std::string Name;
            std::set<entt::id_type> Components;
        };

        struct WaitingForParent {
            YAML::Node Saved;
            Thane::Reach Reach;
        };

        struct TakenOut {
            Thane::Entity Entity;
            GUID Parent;
            TransformComponent InWorld;
        };

        void OnAdded(entt::registry& registry, entt::entity entity) { m_HasNew = true; }

        bool WasMadeWhilePlaying(Entity entity) const;
        bool IsRemembered(Entity entity) const;
        bool WasMovedFromItsParent(Entity entity) const;
        bool IsStoredWhole(Entity entity) const;
        Entity FindKeptParent(Entity entity) const;
        bool IsFromElsewhere(const std::optional<std::string>& builtIn) const;
        bool IsStoredInParent(Entity entity) const;

        GUID FindLastingID(Entity entity);
        bool IsIDTaken(const GUID& id, Entity entity) const;
        void NoteDouble(Entity entity);
        void GiveLastingID(Entity entity);
        void GiveLastingIDs();

        void Remember(Entity entity, const std::string& key, bool isAdded);
        void FreeUnusedNames();
        Entity FindBuiltDouble(Entity entity, const std::string& key) const;
        void FindNew();

        void AddParts(Entity parent, Entity keptParent, std::vector<Remembered*>& found);
        std::vector<Remembered*> AddNewParts(size_t firstNew);
        bool TakeOverFromPart(Remembered& remembered);
        void NoteHowItWasBuilt(Remembered& remembered, const PersistentComponent& rule) const;
        static const PersistentComponent& GetRule(const Remembered& remembered);

        bool IsGone(const GUID& id) const;
        TransformComponent FindStoredPlaceInWorld(Entity entity) const;
        void LeaveWhatIsBuiltInside(Entity entity, const std::set<GUID>& replaced);
        void PlaceWhatWasTakenOut();
        std::map<GUID, entt::entity> RemoveBuilt(const std::set<GUID>& replaced, const std::set<GUID>& gone);
        void PutBackIntoParents();
        void RestoreBuilt();

        Storage& GetStorage(const StorageHome& home) const;
        StoredEntities& GetStored(const StorageHome& home) const { return *GetStorage(home).m_Entities; }
        bool WasReset(const StorageHome& home) const { return GetStorage(home).m_ResetCount != m_ResetCounts.at(home); }

        const WaitingForParent* FindWaitingForCarrier(Entity entity) const;
        StorageHome FindHome(Entity entity) const;
        StorageHome FindLastHome(const Remembered& remembered) const;
        bool IsTakenAway(const StorageHome& home, const std::optional<std::string>& builtIn) const;
        bool IsTakenAway(const Remembered& remembered) const { return IsTakenAway(FindLastHome(remembered), remembered.BuiltIn); }
        bool IsInOneThatStays(Entity entity) const;

        void MakeRoomInAdded() const;
        void ForgetHeld(const Remembered& remembered) const;
        void StoreChanges(Remembered& remembered, const std::string& key, const StorageHome& home, YAML::Node changes) const;
        void StoreRemoved(const Remembered& remembered, const StorageHome& home) const;
        void StoreEntity(Remembered& remembered) const;
        void StorePart(Remembered& part) const;
        void ForgetGone();
        void RenameNumbered(std::string Remembered::* from, std::string Remembered::* to);

        static ComponentData SaveComponents(Entity entity, const PersistentComponent& rule);
        bool WasRemoved(const ComponentType& type, const Remembered& remembered, const PersistentComponent& rule) const;
        YAML::Node FindChanges(const Remembered& remembered, const PersistentComponent& rule) const;
        const PersistentComponent& FindRule(Entity entity) const;
        YAML::Node SaveWhole(Entity entity) const;

        void GiveBackNames(const std::vector<Remembered*>& built) const;
        static void GiveBack(Remembered& remembered, const YAML::Node& changes);
        static void GiveBackComponent(const Remembered& remembered, const ComponentType& type, const YAML::Node& changes);

        Scene& m_Scene;
        std::string m_SceneName;

        bool m_IsBuilding = true;
        std::map<entt::entity, BuiltEntity> m_BuiltEntities;
        std::unordered_map<GUID, entt::entity> m_ByLastingID;
        std::map<entt::entity, Entity> m_OwnersOfTakenIDs;

        std::set<entt::entity> m_ReturnedEntities;
        std::vector<WaitingForParent> m_WaitForParents;
        std::vector<TakenOut> m_TakenOut;

        bool m_HasNew = true;
        std::set<entt::entity> m_Seen;

        std::map<entt::entity, StorageHome> m_BuiltHomes;
        std::vector<Remembered> m_Entities;
        std::map<entt::entity, Remembered> m_Parts;
        size_t m_FirstNew = 0;

        UsedNames m_UsedNames;
        std::map<std::string, Entity> m_BuiltByKey;

        std::map<StorageHome, uint32_t> m_ResetCounts;
    };
}
