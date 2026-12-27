#pragma once

#include <compare>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <entt/entt.hpp>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Storage/FieldsYAML.h>
#include <Storage/SavedNames.h>
#include <Storage/Variables.h>
#include <Utils/GUID.h>
#include <Utils/TypeName.h>

namespace Thane {
    class StorageSnapshot;
    struct StoredEntities;
    struct StoredThing;

    enum class Reach { ThisScene, EveryScene };

    enum class Lifetime { Run, Playthrough, Profile };

    struct StorageHome {
        Thane::Reach Reach = Thane::Reach::ThisScene;
        Thane::Lifetime Lifetime = Thane::Lifetime::Playthrough;

        auto operator<=>(const StorageHome& other) const = default;
    };

    class Storage {
    public:
        static Storage& Get(Lifetime lifetime);
        static Storage& GetForScene(const std::string& scene, Lifetime lifetime);

        static StorageSnapshot TakeSnapshot(Lifetime lifetime);
        static void Restore(const StorageSnapshot& snapshot);

        static void Reset(Lifetime lifetime);

        ~Storage();

        Storage(const Storage&) = delete;
        Storage& operator=(const Storage&) = delete;

        Variables& GetValues() { return m_Values; }

        template<typename T>
        T& GetPart() {
            Part& part = m_Parts[entt::type_info<T>::id()];
            if (!part.Object) {
                SavedNames::Add<T>();
                part = Part::MakePart<T>();
                LoadUnclaimedData(part);
            }

            return *static_cast<T*>(part.Object.get());
        }

        void Reset();

        YAML::Node Save() const;
        bool Load(const YAML::Node& saved);

    THANE_INTERNAL:
        static bool IsReadable(const YAML::Node& saved);
        static std::vector<std::string> GetSceneNames(Lifetime lifetime);
        static void Shutdown();

    private:
        struct Part {
            template<typename T>
            static Part MakePart() {
                return { GetTypeName<T>(), CreateRef<T>(),
                         [](void* object) { *static_cast<T*>(object) = T(); },
                         [](const void* object) { return SaveValue(*static_cast<const T*>(object)); },
                         [](void* object, const YAML::Node& data) {
                             T loaded {};
                             LoadValue(data, loaded);
                             *static_cast<T*>(object) = std::move(loaded);
                         } };
            }

            std::string Name;
            Ref<void> Object;

            void (*Reset)(void* object) = nullptr;
            YAML::Node (*Save)(const void* object) = nullptr;
            void (*Load)(void* object, const YAML::Node& data) = nullptr;
        };

        explicit Storage(const StorageHome& home, const std::string& scene = "");

        static Storage& GetForBuilder(const std::string& scene, Lifetime lifetime);
        static std::set<StoredThing> FindWaiting();
        static std::set<GUID> FindThoseElsewhere(const std::string& scene);
        static void TakeOut(const std::set<StoredThing>& things);

        void Clear();
        void LoadAll(const YAML::Node& saved);
        void ForgetRemoved(const std::set<StoredThing>& waiting);
        YAML::Node SaveWith(const std::set<std::string>& waitingElsewhere) const;
        void LoadUnclaimedData(Part& part);

        StorageHome m_Home;
        std::string m_Scene;

        Variables m_Values;
        std::map<entt::id_type, Part> m_Parts;
        std::map<std::string, YAML::Node> m_UnclaimedData;
        Scope<StoredEntities> m_Entities;

        uint32_t m_ResetCount = 0;

        friend struct LifetimeStorages;
        friend class RememberedEntities;
    };
}
