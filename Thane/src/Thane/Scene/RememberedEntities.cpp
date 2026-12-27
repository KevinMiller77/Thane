#include "RememberedEntities.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include <Asset/UnsavedLinks.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Scene.h>
#include <Scene/SceneSerializer.h>
#include <Storage/ChangedFields.h>
#include <Storage/StoredEntities.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Components        );
    Str( RemovedComponents );
    Str( Children          );
    Str( Name              );

    Str( Parent            );
    Str( Id                );

    Str( Transform         );
    Str( Translation       );
    Str( Rotation          );
    Str( Scale             );

    static bool IsOutsideKeepAndForget(const ComponentType& type) {
        return type.ID == entt::type_info<PersistentComponent>::id() || type.ID == entt::type_info<NativeScriptComponent>::id();
    }

    static bool IsKept(const ComponentType& type, const PersistentComponent& rule) {
        return !IsOutsideKeepAndForget(type) && rule.Keeps(type.Name);
    }

    static void SavePlace(const TransformComponent& place, YAML::Node transform) {
        transform[Str::Translation] = place.Translation;
        transform[Str::Rotation] = place.Rotation;
        transform[Str::Scale] = place.Scale;
    }

    static YAML::Node SaveComponent(const ComponentType& type, Entity entity) {
        YAML::Node data;
        if (type.Save)
            type.Save(entity, data);

        return YAML::Clone(data);
    }

    static std::vector<std::string> FindFieldsWithUnsavedLink(const YAML::Node& data, const UnsavedLinks& links) {
        std::vector<std::string> names;
        if (data.IsMap()) {
            for (const auto& field : data) {
                if (links.Contains(field.second))
                    names.push_back(field.first.Scalar());
            }
        }

        return names;
    }

    // An empty field would take away what the scene built. Without the field, it stays
    static void RemoveFields(YAML::Node data, const std::vector<std::string>& names) {
        for (const std::string& name : names)
            data.remove(name);
    }

    RememberedEntities::RememberedEntities(Scene& scene, const std::string& sceneName)
        : m_Scene(scene), m_SceneName(sceneName) {
        for (Reach reach : { Reach::EveryScene, Reach::ThisScene }) {
            for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile })
                m_ResetCounts[{ reach, lifetime }] = GetStorage({ reach, lifetime }).m_ResetCount;
        }

        scene.m_Registry.on_construct<PersistentComponent>().connect<&RememberedEntities::OnAdded>(*this);
    }

    RememberedEntities::~RememberedEntities() {
        m_Scene.m_Registry.on_construct<PersistentComponent>().disconnect<&RememberedEntities::OnAdded>(*this);
    }

    Storage& RememberedEntities::GetStorage(const StorageHome& home) const {
        return home.Reach == Reach::EveryScene ? Storage::Get(home.Lifetime) : Storage::GetForScene(m_SceneName, home.Lifetime);
    }

    bool RememberedEntities::WasMadeWhilePlaying(Entity entity) const {
        return m_ReturnedEntities.count(entity) > 0 || (!m_IsBuilding && m_BuiltEntities.count(entity) == 0);
    }

    bool RememberedEntities::IsRemembered(Entity entity) const {
        return m_BuiltHomes.count(entity) > 0 && entity.HasComponent<PersistentComponent>();
    }

    bool RememberedEntities::WasMovedFromItsParent(Entity entity) const {
        auto built = m_BuiltEntities.find(entity);
        return !WasMadeWhilePlaying(entity) && built != m_BuiltEntities.end() && built->second.Parent != entity.GetParent();
    }

    // Its scene doesn't build it, or builds it somewhere else, or no longer builds what it is in
    bool RememberedEntities::IsStoredWhole(Entity entity) const {
        const StorageHome& builtHome = m_BuiltHomes.at(entity);
        if (WasMadeWhilePlaying(entity) || WasMovedFromItsParent(entity) || builtHome.Reach == Reach::EveryScene || entity.GetComponent<PersistentComponent>().GetHome() != builtHome)
            return true;

        for (auto built = m_BuiltEntities.find(entity); built != m_BuiltEntities.end(); built = m_BuiltEntities.find(built->second.Parent)) {
            Entity parent(built->second.Parent, &m_Scene);
            if (IsRemembered(parent))
                return IsStoredWhole(parent);
            if (m_BuiltHomes.count(parent) > 0 && !parent.IsValid())
                return true;
        }

        return false;
    }

    // The closest one that is kept. What is between them is kept with it, unless it was moved there
    Entity RememberedEntities::FindKeptParent(Entity entity) const {
        Entity child = entity;
        for (Entity parent = entity.GetParent(); parent; parent = parent.GetParent()) {
            if (!IsRemembered(child) && WasMovedFromItsParent(child))
                return {};
            if (IsRemembered(parent))
                return parent;

            child = parent;
        }

        return {};
    }

    // Then a reset of this scene doesn't take it away. What the scene builds comes back by itself
    bool RememberedEntities::IsFromElsewhere(const std::optional<std::string>& builtIn) const {
        return builtIn && *builtIn != m_SceneName;
    }

    // Unless it is kept for another time, goes to the next scene and its parent doesn't, or a reset takes only its parent away
    bool RememberedEntities::IsStoredInParent(Entity entity) const {
        const Entity parent = FindKeptParent(entity);
        if (!parent || !IsStoredWhole(parent))
            return false;

        const StorageHome home = entity.GetComponent<PersistentComponent>().GetHome(), parentHome = FindHome(parent);
        if (parentHome.Reach == Reach::EveryScene)
            return parentHome.Lifetime == home.Lifetime;

        return parentHome == home && (IsFromElsewhere(parent.GetComponent<PersistentComponent>().m_BuiltIn) || !IsFromElsewhere(entity.GetComponent<PersistentComponent>().m_BuiltIn));
    }

    static bool IsOfEveryScene(Entity entity) {
        return entity.HasComponent<PersistentComponent>() && entity.GetComponent<PersistentComponent>().Reach == Reach::EveryScene;
    }

    static const std::string& GetKeptName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : entity.GetName();
    }

    // The name the game gave it, without a number
    static const std::string& GetEntityName(Entity entity) {
        return entity.GetComponent<IdentityComponent>().WantedName;
    }

    // Without the number it got, because who else is there isn't the same at each visit
    static const std::string& GetWantedName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : GetEntityName(entity);
    }

    // One of every scene has the same ID in all of them. Others with the same name differ by their scene and parent
    GUID RememberedEntities::FindLastingID(Entity entity) {
        const std::string& name = GetWantedName(entity);
        if (IsOfEveryScene(entity))
            return GUID::FromName("", name);

        Entity parent = entity.GetParent();
        if (!parent)
            return GUID::FromName(m_SceneName, name);

        GiveLastingID(parent);
        return GUID::FromName(parent.GetComponent<IdentityComponent>().ID.ToString(), name);
    }

    // Of one scene also when it is gone, or the next one with its name would get its ID
    bool RememberedEntities::IsIDTaken(const GUID& id, Entity entity) const {
        auto same = m_ByLastingID.find(id);
        return same != m_ByLastingID.end() && (!IsOfEveryScene(entity) || m_Scene.m_Registry.valid(same->second));
    }

    // Two that the scene builds with one persistent name. Only one of them can be kept
    void RememberedEntities::NoteDouble(Entity entity) {
        auto same = m_ByLastingID.find(entity.GetComponent<IdentityComponent>().ID);
        if (same == m_ByLastingID.end() || !entity.HasComponent<PersistentComponent>() || entity.GetComponent<PersistentComponent>().Name.empty())
            return;

        Entity other(same->second, &m_Scene);
        if (other.IsValid() && other.HasComponent<PersistentComponent>())
            m_OwnersOfTakenIDs[entity] = other;
    }

    // Those with one name and place get IDs in the order in which they are built
    void RememberedEntities::GiveLastingID(Entity entity) {
        auto& identity = entity.GetComponent<IdentityComponent>();
        auto known = m_ByLastingID.find(identity.ID);
        if (m_ReturnedEntities.count(entity) > 0 || (known != m_ByLastingID.end() && known->second == entity))
            return;

        if (!identity.HasSavedID || IsOfEveryScene(entity)) {
            identity.ID = FindLastingID(entity);
            NoteDouble(entity);
            while (IsIDTaken(identity.ID, entity))
                identity.ID = GUID::FromName(identity.ID.ToString(), GetWantedName(entity));
        }

        m_ByLastingID[identity.ID] = entity;
    }

    // Those that are kept go first, because only one can have an ID
    void RememberedEntities::GiveLastingIDs() {
        auto persistent = m_Scene.GetView<PersistentComponent>();
        for (auto handle = persistent.rbegin(); handle != persistent.rend(); ++handle)
            GiveLastingID({ *handle, &m_Scene });

        auto all = m_Scene.GetView<IdentityComponent>();
        for (auto handle = all.rbegin(); handle != all.rend(); ++handle)
            GiveLastingID({ *handle, &m_Scene });
    }

    static bool IsInOneOfEveryScene(Entity entity) {
        const Entity parent = entity.GetParent();
        return parent && (IsOfEveryScene(parent) || IsInOneOfEveryScene(parent));
    }

    // What is built inside of one of every scene is built with it, whichever scene does that
    void RememberedEntities::Remember(Entity entity, const std::string& key, bool isAdded) {
        const StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        if (!isAdded)
            m_BuiltByKey[key] = entity;

        auto& builtIn = entity.GetComponent<PersistentComponent>().m_BuiltIn;
        const bool joinedLater = !isAdded && !m_IsBuilding;
        const bool isOfEveryScene = !joinedLater && (home.Reach == Reach::EveryScene || (!isAdded && IsInOneOfEveryScene(entity)));
        if ((!isAdded && !builtIn) || (isOfEveryScene && m_ReturnedEntities.count(entity) == 0))
            builtIn = isOfEveryScene ? "" : m_SceneName;

        m_UsedNames.Add(GetKeptName(entity));
        m_BuiltHomes[entity] = home;

        const uint32_t builderResetCount = builtIn ? Storage::GetForBuilder(*builtIn, home.Lifetime).m_ResetCount : 0;
        m_Entities.push_back({ .Entity = entity, .ID = entity.GetComponent<IdentityComponent>().ID, .Key = key, .IsAdded = isAdded, .BuiltIn = builtIn, .BuiltHome = home, .BuilderResetCount = builderResetCount });
    }

    // Something made during play is gone for good. What the scene builds is there again in a new playthrough
    void RememberedEntities::FreeUnusedNames() {
        for (Remembered& remembered : m_Entities) {
            if (remembered.IsAdded && !remembered.HasFreedName && !remembered.Entity.IsValid()) {
                m_UsedNames.Remove(remembered.Key);
                remembered.HasFreedName = true;
            }
        }
    }

    // The scene built it before, with the same persistent name or the same place and name
    Entity RememberedEntities::FindBuiltDouble(Entity entity, const std::string& key) const {
        auto sameID = m_OwnersOfTakenIDs.find(entity);
        if (sameID != m_OwnersOfTakenIDs.end())
            return sameID->second;

        auto sameKey = m_BuiltByKey.find(key);
        return sameKey != m_BuiltByKey.end() ? sameKey->second : Entity();
    }

    void RememberedEntities::FindNew() {
        if (!std::exchange(m_HasNew, false))
            return;

        FreeUnusedNames();

        std::vector<Entity> found;
        auto view = m_Scene.GetView<PersistentComponent>();
        for (auto handle = view.rbegin(); handle != view.rend(); ++handle) {
            if (m_Seen.insert(*handle).second)
                found.push_back({ *handle, &m_Scene });
        }

        for (Entity entity : found) {
            entity.GetComponent<PersistentComponent>().LogProblemsAs(GetKeptName(entity));

            std::string& ownName = entity.GetComponent<PersistentComponent>().Name;
            if (ownName.empty() && entity.HasDefaultName()) {
                LOG_ERR("[Storage] %s in %s needs a name, so it isn't kept\n", entity.GetName().c_str(), m_SceneName.c_str());
                continue;
            }

            const bool isAdded = WasMadeWhilePlaying(entity);
            const std::string wantedName = GetKeptName(entity);
            if (isAdded)
                ownName = m_UsedNames.FindFree(wantedName, "");
            if (isAdded && IsOfEveryScene(entity))
                GiveLastingID(entity);

            const std::string key = ownName.empty() ? entity.GetComponent<IdentityComponent>().ID.ToString() : ownName;
            Entity same = isAdded ? Entity() : FindBuiltDouble(entity, key);
            if (same && same.IsValid())
                LOG_ERR("[Storage] %s and %s in %s are both kept as %s, so the second one isn't kept\n", same.GetName().c_str(), entity.GetName().c_str(), m_SceneName.c_str(), GetKeptName(entity).c_str());
            else
                Remember(entity, key, isAdded);

            if (m_ReturnedEntities.count(entity) > 0 && ownName != wantedName)
                m_Entities.back().NameElsewhere = wantedName;
        }
    }

    static void AddIDs(const YAML::Node& entity, std::set<GUID>& ids) {
        ids.insert(GUID::FromString(ReadText(entity[Str::Id])));
        for (const YAML::Node& child : entity[Str::Children])
            AddIDs(child, ids);
    }

    bool RememberedEntities::IsGone(const GUID& id) const {
        return std::any_of(m_ResetCounts.begin(), m_ResetCounts.end(), [&](const auto& home) { return GetStored(home.first).Removed.contains(id.ToString()); });
    }

    static bool IsPartOfTree(Entity entity, Entity root) {
        for (Entity parent = entity; parent; parent = parent.GetParent()) {
            if (parent == root)
                return true;
        }

        return false;
    }

    // What is stored about its place is seen from its parent, so it has to be known before it is taken out of that
    TransformComponent RememberedEntities::FindStoredPlaceInWorld(Entity entity) const {
        const ComponentType& type = *ComponentTypes::Find(Str::Transform);
        const PersistentComponent& rule = entity.GetComponent<PersistentComponent>();
        const StoredEntities& stored = GetStored(rule.GetHome());
        const auto changes = stored.Changed.find(rule.Name.empty() ? entity.GetComponent<IdentityComponent>().ID.ToString() : rule.Name);
        if (IsRemembered(entity) || !IsKept(type, rule) || changes == stored.Changed.end())
            return entity.GetWorldTransform();

        const TransformComponent asBuilt = entity.GetComponent<TransformComponent>();
        try {
            if (const YAML::Node place = changes->second[Str::Components][Str::Transform])
                type.Load(entity, ApplyChangedFields(SaveComponent(type, entity), place));
        } catch (const YAML::Exception&) {
            entity.GetComponent<TransformComponent>() = asBuilt;
        }

        const TransformComponent inWorld = entity.GetWorldTransform();
        entity.GetComponent<TransformComponent>() = asBuilt;

        return inWorld;
    }

    // What it is built in is elsewhere, or came back without it
    void RememberedEntities::LeaveWhatIsBuiltInside(Entity entity, const std::set<GUID>& replaced) {
        if (!entity.HasComponent<ChildrenComponent>())
            return;

        for (Entity child : std::vector<Entity>(entity.GetComponent<ChildrenComponent>().Children)) {
            const GUID id = child.GetComponent<IdentityComponent>().ID;
            if (!child.HasComponent<PersistentComponent>())
                LeaveWhatIsBuiltInside(child, replaced);
            if (!child.HasComponent<PersistentComponent>() || replaced.contains(id) || IsGone(id))
                continue;

            m_BuiltEntities.try_emplace(child, BuiltEntity { entity, GetEntityName(child) });

            child.GetComponent<PersistentComponent>().m_BuiltIn = IsInOneOfEveryScene(child) ? "" : m_SceneName;

            m_TakenOut.push_back({ child, entity.GetComponent<IdentityComponent>().ID, FindStoredPlaceInWorld(child) });
            child.ClearParent();
        }
    }

    // Back into its parent if that is here. If not, it stands where it was in the world
    void RememberedEntities::PlaceWhatWasTakenOut() {
        for (const TakenOut& taken : std::exchange(m_TakenOut, {})) {
            Entity entity = taken.Entity, parent = m_Scene.FindEntity(taken.Parent);
            if (!entity.IsValid() || entity.GetParent())
                continue;

            if (parent && !IsPartOfTree(parent, entity))
                entity.SetParent(parent);
            else
                entity.GetComponent<TransformComponent>() = taken.InWorld;
        }
    }

    // Those that are replaced are in another scene, or came back
    std::map<GUID, entt::entity> RememberedEntities::RemoveBuilt(const std::set<GUID>& replaced, const std::set<GUID>& gone) {
        for (const GUID& id : replaced) {
            auto built = m_ByLastingID.find(id);
            if (built != m_ByLastingID.end() && m_Scene.m_Registry.valid(built->second))
                LeaveWhatIsBuiltInside({ built->second, &m_Scene }, replaced);
        }

        std::set<GUID> ids = replaced;
        ids.insert(gone.begin(), gone.end());

        std::map<GUID, entt::entity> removed;
        for (const GUID& id : ids) {
            auto built = m_ByLastingID.find(id);
            if (built != m_ByLastingID.end() && built->second != entt::null)
                removed[id] = std::exchange(built->second, entt::null);
        }

        for (const auto& [id, handle] : removed)
            m_Scene.RemoveEntity({ handle, &m_Scene });

        return removed;
    }

    static void PutBackIntoParent(Entity entity, Entity parent, const YAML::Node& saved) {
        if (IsPartOfTree(parent, entity)) {
            LOG_ERR("[Storage] %s can't be in %s again, because that is in it now\n", entity.GetName().c_str(), parent.GetName().c_str());
            return;
        }

        const TransformComponent inWorld = entity.GetComponent<TransformComponent>();
        try {
            if (saved[Str::Parent][Str::Transform])
                ComponentTypes::Find(Str::Transform)->Load(entity, saved[Str::Parent][Str::Transform]);
        } catch (const YAML::Exception&) {
            entity.GetComponent<TransformComponent>() = inWorld;
            throw;
        }

        entity.SetParent(parent);
        entity.SetName(ReadText(saved[Str::Name]));
    }

    // A parent that isn't here yet may be made in SceneEntered. One that isn't here any more leaves it where it stood in the world
    void RememberedEntities::PutBackIntoParents() {
        if (m_WaitForParents.empty())
            return;

        std::unordered_map<GUID, Entity> entityByID;
        for (entt::entity handle : m_Scene.GetView<IdentityComponent>())
            entityByID[Entity(handle, &m_Scene).GetComponent<IdentityComponent>().ID] = { handle, &m_Scene };

        for (const WaitingForParent& waiting : std::exchange(m_WaitForParents, {})) {
            const YAML::Node& saved = waiting.Saved;
            Entity entity;
            try {
                entity = entityByID[GUID::FromString(ReadText(saved[Str::Id]))];
                Entity parent = entityByID[GUID::FromString(ReadText(saved[Str::Parent][Str::Id]))];
                if (!parent)
                    m_WaitForParents.push_back(waiting);
                else if (entity && !entity.GetParent())
                    PutBackIntoParent(entity, parent, saved);
            } catch (const YAML::Exception& error) {
                const std::string name = entity ? GetKeptName(entity) : ReadText(saved[Str::Name]);
                LOG_ERR("[Storage] The parent of %s is broken: %s\n", name.c_str(), error.what());
            }
        }
    }

    RememberedEntities::ComponentData RememberedEntities::SaveComponents(Entity entity, const PersistentComponent& rule) {
        ComponentData components;
        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (type.Has(entity) && IsKept(type, rule))
                components[type.Name] = SaveComponent(type, entity);
        }

        return components;
    }

    // What is gone or replaced goes first, so the names of what comes back are free. Those that come along are next, so they keep their names.
    // One that comes back gets the handle of the one it replaces, so what the scene builds still links to it, such as a camera
    std::vector<Entity> RememberedEntities::RestoreEntities() {
        YAML::Node entities;
        std::set<GUID> replaced = Storage::FindThoseElsewhere(m_SceneName), returning, gone;
        for (auto home = m_ResetCounts.rbegin(); home != m_ResetCounts.rend(); ++home) {
            const StoredEntities& stored = GetStored(home->first);
            for (const YAML::Node& entity : stored.Added) {
                entities.push_back(entity);
                AddIDs(entity, returning);
                if (entity[Str::Parent])
                    m_WaitForParents.push_back({ entity, home->first.Reach });
            }

            for (const std::string& id : stored.Removed)
                gone.insert(GUID::FromString(id));
        }

        GiveLastingIDs();
        replaced.insert(returning.begin(), returning.end());

        std::map<GUID, entt::entity> freeHandles;
        for (const auto& [id, handle] : RemoveBuilt(replaced, gone)) {
            if (returning.count(id) > 0)
                freeHandles[id] = m_Scene.m_Registry.create(handle);
        }

        auto create = [&](const YAML::Node& saved) {
            auto free = freeHandles.extract(GUID::FromString(ReadText(saved[Str::Id])));
            return free ? m_Scene.CreateEntityAt(free.mapped(), "") : m_Scene.CreateEntity();
        };

        const std::vector<Entity> returned = SceneSerializer::AddEntities(m_Scene, entities, create);
        m_ReturnedEntities.insert(returned.begin(), returned.end());

        GiveBackToNew();

        PutBackIntoParents();

        PlaceWhatWasTakenOut();

        std::vector<Entity> arrived;
        std::copy_if(returned.begin(), returned.end(), std::back_inserter(arrived), [](Entity entity) { return !entity.GetParent() && IsOfEveryScene(entity); });

        return arrived;
    }

    // What the game makes in SceneEntered counts as built. One of every scene that died is wanted again, but not one that waits in another scene
    void RememberedEntities::RestoreBuilt() {
        std::set<GUID> replaced = Storage::FindThoseElsewhere(m_SceneName), gone;
        for (entt::entity returned : m_ReturnedEntities) {
            if (Entity entity(returned, &m_Scene); entity.IsValid())
                replaced.insert(entity.GetComponent<IdentityComponent>().ID);
        }

        for (const auto& [home, resetCount] : m_ResetCounts) {
            for (const std::string& id : GetStored(home).Removed) {
                if (home.Reach == Reach::ThisScene)
                    gone.insert(GUID::FromString(id));
            }
        }

        GiveLastingIDs();
        RemoveBuilt(replaced, gone);
        GiveBackToNew();
        PutBackIntoParents();
        PlaceWhatWasTakenOut();
    }

    // Children without a component of their own are kept as their parent is. What was made during play isn't, as anywhere else
    void RememberedEntities::AddParts(Entity parent, Entity keptParent, std::vector<Remembered*>& found) {
        if (!parent.HasComponent<ChildrenComponent>())
            return;

        for (Entity child : parent.GetComponent<ChildrenComponent>().Children) {
            if (!child.IsValid() || child.HasComponent<PersistentComponent>() || WasMadeWhilePlaying(child) || WasMovedFromItsParent(child))
                continue;

            const GUID& id = child.GetComponent<IdentityComponent>().ID;
            const auto [known, isNew] = m_Parts.try_emplace(child, Remembered { .Entity = child, .ID = id, .Key = id.ToString(), .IsAdded = false });
            Remembered& part = known->second;
            if (isNew)
                NoteHowItWasBuilt(part, PersistentComponent());
            if (part.KeptParent != keptParent)
                found.push_back(&part);

            part.KeptParent = keptParent;
            part.BuiltHome = m_BuiltHomes.at(keptParent);
            AddParts(child, keptParent, found);
        }
    }

    // Also those that somebody closer begins to keep. While the scene is built, something can still be put into what is known already
    std::vector<RememberedEntities::Remembered*> RememberedEntities::AddNewParts(size_t firstNew) {
        std::vector<Remembered*> found;
        for (size_t i = m_IsBuilding ? 0 : firstNew; i < m_Entities.size(); i++) {
            const Remembered& remembered = m_Entities[i];
            if (!remembered.IsAdded && remembered.BuiltHome.Reach == Reach::ThisScene && IsRemembered(remembered.Entity))
                AddParts(remembered.Entity, remembered.Entity, found);
        }

        return found;
    }

    // One that gets a component of its own was noted as a part, when it was still as built
    bool RememberedEntities::TakeOverFromPart(Remembered& remembered) {
        auto found = m_Parts.extract(remembered.Entity);
        if (!found)
            return false;

        Remembered& part = found.mapped();
        remembered.BecameLater = part.BecameLater;
        remembered.BuiltName = part.BuiltName;
        remembered.Built = std::move(part.Built);
        if (part.Key == remembered.Key)
            remembered.Held = std::move(part.Held);

        return true;
    }

    void RememberedEntities::NoteHowItWasBuilt(Remembered& remembered, const PersistentComponent& rule) const {
        remembered.BecameLater = !m_IsBuilding;
        if (m_IsBuilding)
            remembered.Built = SaveComponents(remembered.Entity, rule);
        remembered.BuiltName = m_IsBuilding ? GetEntityName(remembered.Entity) : m_BuiltEntities.at(remembered.Entity).Name;
    }

    const PersistentComponent& RememberedEntities::GetRule(const Remembered& remembered) {
        const Entity entity = remembered.Entity.HasComponent<PersistentComponent>() ? remembered.Entity : remembered.KeptParent;
        return entity.GetComponent<PersistentComponent>();
    }

    void RememberedEntities::EndBuilding() {
        RestoreBuilt();

        m_IsBuilding = false;
        m_Scene.m_Registry.each([this](entt::entity entity) {
            BuiltEntity& built = m_BuiltEntities.try_emplace(entity, BuiltEntity { Entity(entity, &m_Scene).GetParent(), GetEntityName({ entity, &m_Scene }) }).first->second;
            m_Scene.m_Registry.visit(entity, [&](entt::id_type id) { built.Components.insert(id); });
        });
    }

    // All of them are looked at before one is changed, because they can link to each other
    void RememberedEntities::GiveBackToNew() {
        FindNew();

        const size_t firstNew = std::exchange(m_FirstNew, m_Entities.size());
        std::vector<Remembered*> found;
        for (size_t i = firstNew; i < m_Entities.size(); i++) {
            if (m_Entities[i].Entity.IsValid())
                found.push_back(&m_Entities[i]);
        }

        std::vector<Remembered*> built;
        std::copy_if(found.begin(), found.end(), std::back_inserter(built), [](const Remembered* remembered) { return !remembered->IsAdded; });
        for (Remembered* remembered : built) {
            if (!TakeOverFromPart(*remembered))
                NoteHowItWasBuilt(*remembered, GetRule(*remembered));
        }

        const std::vector<Remembered*> parts = AddNewParts(firstNew);
        found.insert(found.end(), parts.begin(), parts.end());
        for (const Remembered* remembered : found) {
            if (const PersistentComponent& rule = GetRule(*remembered); rule.KeepsUnlisted())
                SceneSerializer::WarnAboutUnregistered(remembered->Entity, &rule);
        }

        built.insert(built.end(), parts.begin(), parts.end());

        GiveBackNames(built);
        for (Remembered* remembered : built) {
            const StoredEntities& stored = GetStored(remembered->BuiltHome);
            auto changes = stored.Changed.find(remembered->Key);
            if (changes != stored.Changed.end())
                GiveBack(*remembered, changes->second);
        }
    }

    // All of them let go of their names first, because one can have the old name of another
    void RememberedEntities::GiveBackNames(const std::vector<Remembered*>& built) const {
        std::vector<std::pair<Entity, std::string>> renamed;
        for (const Remembered* remembered : built) {
            if (remembered->Held.contains(remembered->BuiltHome))
                continue;

            const StoredEntities& stored = GetStored(remembered->BuiltHome);
            auto changes = stored.Changed.find(remembered->Key);
            const std::string name = changes != stored.Changed.end() && changes->second.IsMap() ? ReadText(changes->second[Str::Name]) : "";
            if (!name.empty())
                renamed.push_back({ remembered->Entity, name });
        }

        for (auto& [entity, name] : renamed)
            entity.SetName("");
        for (auto& [entity, name] : renamed)
            entity.SetName(name);
    }

    // It holds what it was given. The rest stays in the storage: what the rule that counts now leaves out, and a type that this version doesn't know
    void RememberedEntities::GiveBack(Remembered& remembered, const YAML::Node& changes) {
        const bool isFirst = !remembered.Held.contains(remembered.BuiltHome);
        std::set<std::string>& held = remembered.Held[remembered.BuiltHome];
        const auto findNew = [&](const std::string& name) {
            const ComponentType* type = ComponentTypes::Find(name);
            return type && IsKept(*type, GetRule(remembered)) && held.insert(name).second ? type : nullptr;
        };

        try {
            for (const auto& component : changes[Str::Components]) {
                if (const ComponentType* type = findNew(component.first.Scalar()))
                    GiveBackComponent(remembered, *type, component.second);
            }

            for (const YAML::Node& name : changes[Str::RemovedComponents]) {
                const ComponentType* type = findNew(ReadText(name));
                if (type && type->Has(remembered.Entity))
                    type->Remove(remembered.Entity);
            }

            if (isFirst)
                PersistentComponent::WarnAboutOldValues(changes, GetKeptName(remembered.Entity));
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] What is stored about %s is broken: %s\n", GetKeptName(remembered.Entity).c_str(), error.what());
        }
    }

    // While madeByScene is there, a link to something that the scene's code made is found by its ID
    void RememberedEntities::GiveBackComponent(const Remembered& remembered, const ComponentType& type, const YAML::Node& changes) {
        Entity entity = remembered.Entity;
        auto built = remembered.Built.find(type.Name);
        bool wasBuilt = built != remembered.Built.end();
        bool wasThere = type.Has(entity);
        UnsavedLinks madeByScene;
        const YAML::Node before = wasThere ? SaveComponent(type, entity) : YAML::Node();
        if (HasMissingField(changes))
            type.Reset(entity);

        type.Add(entity);
        if (!type.Load)
            return;

        try {
            type.Load(entity, wasBuilt ? ApplyChangedFields(built->second, changes) : changes);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] The component %s of %s is broken, so it is as built: %s\n", type.Name.c_str(), GetKeptName(entity).c_str(), error.what());
            if (wasThere)
                type.Load(entity, before);
            else
                type.Remove(entity);
        }
    }

    // Nobody knows how the scene built one that became persistent later, but which components it had is known
    bool RememberedEntities::WasRemoved(const ComponentType& type, const Remembered& remembered, const PersistentComponent& rule) const {
        if (type.Has(remembered.Entity) || !IsKept(type, rule))
            return false;

        return remembered.BecameLater ? m_BuiltEntities.at(remembered.Entity).Components.count(type.ID) > 0 : remembered.Built.count(type.Name) > 0;
    }

    YAML::Node RememberedEntities::FindChanges(const Remembered& remembered, const PersistentComponent& rule) const {
        UnsavedLinks links;
        const ComponentData components = SaveComponents(remembered.Entity, rule);

        YAML::Node changes(YAML::NodeType::Map);
        if (GetEntityName(remembered.Entity) != remembered.BuiltName)
            changes[Str::Name] = GetEntityName(remembered.Entity);

        for (const auto& [name, data] : components) {
            auto built = remembered.Built.find(name);
            if (built == remembered.Built.end())
                changes[Str::Components][name] = data;
            else if (std::optional<YAML::Node> fields = FindChangedFields(built->second, data))
                changes[Str::Components][name] = *fields;
            else
                continue;

            YAML::Node saved = changes[Str::Components][name];
            const std::vector<std::string> unsaved = FindFieldsWithUnsavedLink(saved, links);
            SceneSerializer::RemoveUnsavedLinks(links, remembered.Entity, name, saved);
            if (built != remembered.Built.end())
                RemoveFields(saved, unsaved);
        }

        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (WasRemoved(type, remembered, rule))
                changes[Str::RemovedComponents].push_back(type.Name);
        }

        return changes;
    }

    // That of its parent if it has none
    const PersistentComponent& RememberedEntities::FindRule(Entity entity) const {
        return (IsRemembered(entity) ? entity : FindKeptParent(entity)).GetComponent<PersistentComponent>();
    }

    // It goes back into a parent that is kept, unless it comes along without it. Without one, it is where it stood in the world
    YAML::Node RememberedEntities::SaveWhole(Entity entity) const {
        EntityFilter filter;
        filter.KeepsChild = [this](Entity child) { return IsRemembered(child) ? IsStoredInParent(child) : !WasMovedFromItsParent(child); };
        filter.KeepsComponent = [this](Entity part, const ComponentType& type) { return IsOutsideKeepAndForget(type) || FindRule(part).Keeps(type.Name); };
        filter.FindRule = [this](Entity part) -> const PersistentComponent& { return FindRule(part); };

        YAML::Node saved = SceneSerializer::SaveEntity(entity, &filter);
        YAML::Node transform = saved[Str::Components][Str::Transform];

        const Entity keptParent = FindKeptParent(entity);
        if (const WaitingForParent* waiting = FindWaitingForCarrier(entity)) {
            saved[Str::Parent] = YAML::Clone(waiting->Saved[Str::Parent]);
        } else if (keptParent && FindHome(keptParent).Reach == FindHome(entity).Reach) {
            saved[Str::Parent][Str::Id] = entity.GetParent().GetComponent<IdentityComponent>().ID.ToString();
            if (transform)
                saved[Str::Parent][Str::Transform] = YAML::Clone(transform);
        }

        if (transform)
            SavePlace(entity.GetWorldTransform(), transform);

        return saved;
    }

    // It came along with its parent, and that isn't in this scene, such as a title without the hero. Null once it is in something else
    const RememberedEntities::WaitingForParent* RememberedEntities::FindWaitingForCarrier(Entity entity) const {
        if (entity.GetParent())
            return nullptr;

        const std::string id = entity.GetComponent<IdentityComponent>().ID.ToString();
        const auto waiting = std::find_if(m_WaitForParents.begin(), m_WaitForParents.end(), [&](const WaitingForParent& other) {
            return other.Reach == Reach::EveryScene && ReadText(other.Saved[Str::Id]) == id;
        });

        return waiting != m_WaitForParents.end() ? &*waiting : nullptr;
    }

    // What is inside something that comes along comes along too, and is kept as long as it says itself
    StorageHome RememberedEntities::FindHome(Entity entity) const {
        StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        const Entity parent = FindKeptParent(entity);
        if (FindWaitingForCarrier(entity) || (parent && FindHome(parent).Reach == Reach::EveryScene))
            home.Reach = Reach::EveryScene;

        return home;
    }

    static YAML::Node FindNotHeld(const YAML::Node& stored, const std::set<std::string>& held) {
        YAML::Node rest(YAML::NodeType::Map);
        if (!stored.IsMap())
            return rest;

        for (const auto& component : stored[Str::Components]) {
            if (!held.contains(component.first.Scalar()))
                rest[Str::Components][component.first.Scalar()] = component.second;
        }

        for (const YAML::Node& name : stored[Str::RemovedComponents]) {
            if (!held.contains(ReadText(name)))
                rest[Str::RemovedComponents].push_back(ReadText(name));
        }

        return rest;
    }

    // It is stored anew after this. What it doesn't hold stays, unless it is gone
    void RememberedEntities::ForgetHeld(const Remembered& remembered) const {
        const std::string id = remembered.ID.ToString();
        for (const auto& [home, resetCount] : m_ResetCounts) {
            if (WasReset(home))
                continue;

            StoredEntities& all = GetStored(home);
            all.Removed.erase(id);
            if (remembered.Key != id)
                all.Changed.erase(id);

            const auto stored = all.Changed.find(remembered.Key);
            const auto held = remembered.Held.find(home);
            if (stored == all.Changed.end() || (remembered.Entity.IsValid() && held == remembered.Held.end()))
                continue;

            const YAML::Node rest = remembered.Entity.IsValid() ? FindNotHeld(stored->second, held->second) : YAML::Node();
            if (rest.size() > 0)
                stored->second = rest;
            else
                all.Changed.erase(stored);
        }
    }

    // Beside what it doesn't hold
    void RememberedEntities::StoreChanges(Remembered& remembered, const std::string& key, const StorageHome& home, YAML::Node changes) const {
        if (changes.size() == 0)
            return;

        std::set<std::string>& held = remembered.Held[home];
        for (const auto& component : changes[Str::Components])
            held.insert(component.first.Scalar());
        for (const YAML::Node& name : changes[Str::RemovedComponents])
            held.insert(ReadText(name));

        YAML::Node& stored = GetStored(home).Changed[key];
        const YAML::Node rest = FindNotHeld(stored, held);
        for (const auto& component : rest[Str::Components])
            changes[Str::Components][component.first.Scalar()] = component.second;
        for (const YAML::Node& name : rest[Str::RemovedComponents])
            changes[Str::RemovedComponents].push_back(ReadText(name));

        stored = changes;
    }

    // It is gone for good. Only the scene that builds it has to know that, unless it was reset since and builds it again
    void RememberedEntities::StoreRemoved(const Remembered& remembered, const StorageHome& home) const {
        if (!remembered.BuiltIn)
            return;

        Storage& storage = Storage::GetForBuilder(*remembered.BuiltIn, home.Lifetime);
        if (storage.m_ResetCount == remembered.BuilderResetCount)
            storage.m_Entities->Removed.insert(remembered.ID.ToString());
    }

    // Where it was built if it is gone, or isn't kept any more
    StorageHome RememberedEntities::FindLastHome(const Remembered& remembered) const {
        return IsRemembered(remembered.Entity) ? FindHome(remembered.Entity) : remembered.BuiltHome;
    }

    // Of a scene that was reset only those from elsewhere are left. If those of every scene were reset too, nobody is
    bool RememberedEntities::IsTakenAway(const StorageHome& home, const std::optional<std::string>& builtIn) const {
        return WasReset(home) && (!IsFromElsewhere(builtIn) || WasReset({ Reach::EveryScene, home.Lifetime }));
    }

    // Such as a coin that was made here, in a box from another scene. It is stored with that, also after a reset
    bool RememberedEntities::IsInOneThatStays(Entity entity) const {
        if (!IsRemembered(entity) || !IsStoredInParent(entity))
            return false;

        const Entity parent = FindKeptParent(entity);
        return !IsTakenAway(FindHome(parent), parent.GetComponent<PersistentComponent>().m_BuiltIn) || IsInOneThatStays(parent);
    }

    // Who is stored now, or is gone, isn't in any other storage. What a storage of this scene got by a reset or a load since stays
    void RememberedEntities::MakeRoomInAdded() const {
        std::set<StoredThing> things;
        for (const Remembered& remembered : m_Entities) {
            if (!IsTakenAway(remembered) || IsInOneThatStays(remembered.Entity))
                things.insert({ remembered.ID.ToString(), remembered.BuiltIn });
        }

        for (const auto& [home, resetCount] : m_ResetCounts) {
            if (!WasReset(home))
                GetStored(home).Added.clear();
        }

        Storage::TakeOut(things);
    }

    // What changed, while its scene builds it where it is. Everything else is stored whole.
    // Without a component of its own it is kept as its parent is, also if it had one before
    void RememberedEntities::StoreEntity(Remembered& remembered) const {
        if (!remembered.IsAdded)
            ForgetHeld(remembered);

        const Entity entity = remembered.Entity;
        const bool isRemembered = IsRemembered(entity);
        if (IsTakenAway(remembered))
            return;

        if (entity.IsValid() && !isRemembered) {
            if (!remembered.IsAdded)
                StorePart(remembered);
            return;
        }

        const StorageHome home = FindLastHome(remembered);
        if (!isRemembered)
            StoreRemoved(remembered, home);
        else if (!IsStoredWhole(entity))
            StoreChanges(remembered, remembered.Key, home, FindChanges(remembered, entity.GetComponent<PersistentComponent>()));
        else if (!IsStoredInParent(entity))
            GetStored(home).Added.push_back(SaveWhole(entity));
    }

    // One that was moved is back at its own place on the next visit. If its parent is stored whole, it is in that
    void RememberedEntities::StorePart(Remembered& part) const {
        ForgetHeld(part);

        const bool isThere = part.Entity.IsValid();
        const Entity parent = isThere ? FindKeptParent(part.Entity) : part.KeptParent;
        if (!parent || !IsRemembered(parent) || IsStoredWhole(parent) || WasReset(FindHome(parent)))
            return;

        if (isThere)
            StoreChanges(part, part.ID.ToString(), FindHome(parent), FindChanges(part, parent.GetComponent<PersistentComponent>()));
        else
            GetStored(FindHome(parent)).Removed.insert(part.ID.ToString());
    }

    // One that got a number, because another one here has its name, has its own name again elsewhere
    void RememberedEntities::RenameNumbered(std::string Remembered::* from, std::string Remembered::* to) {
        for (Remembered& remembered : m_Entities) {
            if (remembered.NameElsewhere.empty() || !remembered.Entity.IsValid() || !remembered.Entity.HasComponent<PersistentComponent>())
                continue;

            std::string& name = remembered.Entity.GetComponent<PersistentComponent>().Name;
            if (name == remembered.*from)
                name = remembered.*to;
        }
    }

    // That they are gone was stored. What a storage gets by a reset or a load after that is right without them
    void RememberedEntities::ForgetGone() {
        FreeUnusedNames();
        std::erase_if(m_Entities, [](const Remembered& remembered) { return !remembered.Entity.IsValid(); });
        m_FirstNew = m_Entities.size();
    }

    void RememberedEntities::Store() {
        if (m_IsBuilding)
            RestoreBuilt();
        else
            GiveBackToNew();

        StoreKnown();
    }

    void RememberedEntities::StoreKnown() {
        RenameNumbered(&Remembered::Key, &Remembered::NameElsewhere);

        MakeRoomInAdded();
        for (Remembered& remembered : m_Entities)
            StoreEntity(remembered);
        for (auto& [handle, part] : m_Parts)
            StorePart(part);

        RenameNumbered(&Remembered::NameElsewhere, &Remembered::Key);
        ForgetGone();
    }
}
