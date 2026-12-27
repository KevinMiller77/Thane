#include "Storage.h"

#include <algorithm>
#include <iterator>

#include <Asset/UnsavedLinks.h>
#include <Core/ThaneCommon.h>
#include <Scene/Scenes.h>
#include <Storage/KnownVariables.h>
#include <Storage/StorageSnapshot.h>
#include <Storage/StoredEntities.h>
#include <Storage/StoredScene.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Values );
    Str( Parts  );
    Str( Scenes );
    Str( Entry  );

    struct LifetimeStorages {
        explicit LifetimeStorages(Thane::Lifetime lifetime) : Lifetime(lifetime), EveryScene({ Reach::EveryScene, lifetime }) {}

        Storage& GetScene(const std::string& name) {
            Scope<Storage>& scene = Scenes[name];
            if (!scene)
                scene = Scope<Storage>(new Storage({ Reach::ThisScene, Lifetime }, name));

            return *scene;
        }

        Thane::Lifetime Lifetime;
        Storage EveryScene;
        std::map<std::string, Scope<Storage>> Scenes;
    };

    static std::map<Lifetime, LifetimeStorages> s_Storages;

    static LifetimeStorages& GetStorages(Lifetime lifetime) {
        return s_Storages.try_emplace(lifetime, lifetime).first->second;
    }

    Storage::Storage(const StorageHome& home, const std::string& scene) : m_Home(home), m_Scene(scene), m_Entities(CreateScope<StoredEntities>()) {
        m_Values.SetOnChange([home, scene](const std::string& name, const Variables::Value* before, const Variables::Value* now) {
            KnownVariables::OnChange(home, scene, name, before, now);
        });
    }

    Storage::~Storage() = default;

    Storage& Storage::Get(Lifetime lifetime) {
        return GetStorages(lifetime).EveryScene;
    }

    Storage& Storage::GetForScene(const std::string& scene, Lifetime lifetime) {
        return GetStorages(lifetime).GetScene(scene);
    }

    void Storage::Reset(Lifetime lifetime) {
        KnownVariables::SendChangesAfter([&] {
            LifetimeStorages& storages = GetStorages(lifetime);
            storages.EveryScene.Clear();
            for (auto& [name, scene] : storages.Scenes)
                scene->Clear();
        });
    }

    static std::vector<Storage*> GetAll(LifetimeStorages& storages) {
        std::vector<Storage*> all = { &storages.EveryScene };
        for (const auto& [name, scene] : storages.Scenes)
            all.push_back(scene.get());

        return all;
    }

    // Everyone is in one storage at most
    std::set<StoredThing> Storage::FindWaiting() {
        std::set<StoredThing> waiting;
        for (auto& [lifetime, storages] : s_Storages) {
            for (const Storage* storage : GetAll(storages))
                waiting.merge(storage->m_Entities->FindAdded());
        }

        return waiting;
    }

    // A scene doesn't build those that wait in another one
    std::set<GUID> Storage::FindThoseElsewhere(const std::string& scene) {
        std::set<GUID> ids;
        for (const auto& [lifetime, storages] : s_Storages) {
            for (const auto& [name, storage] : storages.Scenes) {
                if (name == scene)
                    continue;

                for (const StoredThing& thing : storage->m_Entities->FindAdded()) {
                    if (thing.BuiltIn && (thing.BuiltIn->empty() || *thing.BuiltIn == scene))
                        ids.insert(GUID::FromString(thing.ID));
                }
            }
        }

        return ids;
    }

    Storage& Storage::GetForBuilder(const std::string& scene, Lifetime lifetime) {
        return scene.empty() ? Get(lifetime) : GetForScene(scene, lifetime);
    }

    void Storage::TakeOut(const std::set<StoredThing>& things) {
        for (auto& [lifetime, storages] : s_Storages) {
            for (const Storage* storage : GetAll(storages))
                storage->m_Entities->TakeOut(things);
        }
    }

    // With what the current scene would store if it was left now. A scene also says who it built and is in another one, so that an older game doesn't build them there again
    StorageSnapshot Storage::TakeSnapshot(Lifetime lifetime) {
        Scenes::StoreCurrent();

        LifetimeStorages& storages = GetStorages(lifetime);
        std::map<std::string, std::set<std::string>> waitingByScene;
        for (const auto& [name, scene] : storages.Scenes) {
            for (const StoredThing& thing : scene->m_Entities->FindAdded()) {
                if (thing.BuiltIn)
                    waitingByScene[*thing.BuiltIn].insert(thing.ID);
            }
        }

        YAML::Node data = storages.EveryScene.SaveWith(waitingByScene[""]);
        for (const auto& [name, ids] : waitingByScene) {
            if (!name.empty())
                storages.GetScene(name);
        }

        for (const auto& [name, scene] : storages.Scenes) {
            YAML::Node saved = scene->SaveWith(waitingByScene[name]);
            if (saved.size() > 0)
                data[Str::Scenes][name] = saved;
        }

        if (lifetime == Lifetime::Playthrough && Scenes::GetCurrent())
            data[Str::Entry] = StoredScene { Scenes::GetCurrentName(), Scenes::GetEntry() }.Save();

        return StorageSnapshot(lifetime, data);
    }

    // Who waits in a storage of another lifetime stays there. Removed also has those who are only somewhere else
    void Storage::Restore(const StorageSnapshot& snapshot) {
        LifetimeStorages& storages = GetStorages(snapshot.GetLifetime());
        const YAML::Node& data = *snapshot.m_Data;

        KnownVariables::SendChangesAfter([&] {
            Reset(snapshot.GetLifetime());
            std::set<StoredThing> waiting = FindWaiting();

            storages.EveryScene.LoadAll(data);
            for (const auto& scene : data[Str::Scenes])
                storages.GetScene(scene.first.Scalar()).LoadAll(scene.second);

            for (Storage* storage : GetAll(storages)) {
                storage->m_Entities->TakeOut(waiting);
                waiting.merge(storage->m_Entities->FindAdded());
            }
            for (Storage* storage : GetAll(storages))
                storage->ForgetRemoved(waiting);
        });
    }

    std::vector<std::string> Storage::GetSceneNames(Lifetime lifetime) {
        std::vector<std::string> names;
        for (const auto& [name, scene] : GetStorages(lifetime).Scenes)
            names.push_back(name);

        return names;
    }

    void Storage::Shutdown() {
        s_Storages.clear();
    }

    // A loaded part waits as data until the game asks for it
    void Storage::LoadUnclaimedData(Part& part) {
        auto data = m_UnclaimedData.find(part.Name);
        if (data == m_UnclaimedData.end())
            return;

        try {
            OtherFileScope scope;
            part.Load(part.Object.get(), data->second);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] The part %s is broken, so it starts empty: %s\n", part.Name.c_str(), error.what());
        }

        m_UnclaimedData.erase(data);
    }

    // Who came from another scene and waits in this one stays
    void Storage::Reset() {
        KnownVariables::SendChangesAfter([&] {
            StoredEntities waiting { .Added = m_Entities->Added };
            Clear();

            waiting.TakeOutThoseOf(m_Scene);
            *m_Entities = waiting;
        });
    }

    // Scripts may hold a part, so each one stays where it is
    void Storage::Clear() {
        KnownVariables::SendChangesAfter([&] {
            m_Values = {};
            m_UnclaimedData.clear();
            *m_Entities = {};
            m_ResetCount++;

            for (auto& [type, part] : m_Parts)
                part.Reset(part.Object.get());
        });
    }

    YAML::Node Storage::Save() const {
        return SaveWith({});
    }

    YAML::Node Storage::SaveWith(const std::set<std::string>& waitingElsewhere) const {
        YAML::Node saved(YAML::NodeType::Map);
        if (!m_Values.IsEmpty())
            saved[Str::Values] = m_Values.Save();

        std::map<std::string, YAML::Node> dataByName = m_UnclaimedData;
        for (const auto& [type, part] : m_Parts) {
            UnsavedLinks links;
            YAML::Node data = part.Save(part.Object.get());
            links.RemoveFrom(data, part.Name);
            dataByName[part.Name] = data;
        }

        for (const auto& [name, data] : dataByName)
            saved[Str::Parts][name] = YAML::Clone(data);

        StoredEntities entities = *m_Entities;
        entities.Removed.insert(waitingElsewhere.begin(), waitingElsewhere.end());
        entities.Save(saved);

        return saved;
    }

    bool Storage::IsReadable(const YAML::Node& saved) {
        if (!saved.IsMap())
            return false;

        const YAML::Node values = saved[Str::Values], parts = saved[Str::Parts];
        return (IsMissing(values) || values.IsMap()) && (IsMissing(parts) || parts.IsMap()) && StoredEntities::IsReadable(saved);
    }

    void Storage::ForgetRemoved(const std::set<StoredThing>& waiting) {
        for (const StoredThing& thing : waiting) {
            if (thing.BuiltIn && *thing.BuiltIn == m_Scene)
                m_Entities->Removed.erase(thing.ID);
        }
    }

    void Storage::LoadAll(const YAML::Node& saved) {
        Clear();
        Variables values = Variables::Load(saved[Str::Values]);
        KnownVariables::UseNewNames(values);
        m_Values = values;
        KnownVariables::WarnAboutLoaded(m_Home, m_Values);

        for (const auto& part : saved[Str::Parts])
            m_UnclaimedData[part.first.Scalar()] = YAML::Clone(part.second);

        for (auto& [type, part] : m_Parts)
            LoadUnclaimedData(part);

        *m_Entities = StoredEntities::Load(saved);
    }

    // False if it is broken. Then nothing changes. Who waits in another storage now isn't loaded, and who came from another scene and waits in this one stays
    bool Storage::Load(const YAML::Node& saved) {
        if (!IsReadable(saved)) {
            LOG_ERR("[Storage] The saved data is broken, so it isn't loaded\n");
            return false;
        }

        Scenes::StoreKnown();

        KnownVariables::SendChangesAfter([&] {
            StoredEntities before { .Added = m_Entities->Added };
            Clear();
            const std::set<StoredThing> elsewhere = FindWaiting();

            LoadAll(saved);
            m_Entities->TakeOut(elsewhere);
            ForgetRemoved(elsewhere);
            for (const StoredThing& thing : m_Entities->FindAdded()) {
                if (thing.BuiltIn)
                    GetForBuilder(*thing.BuiltIn, m_Home.Lifetime).m_Entities->Removed.erase(thing.ID);
            }

            before.TakeOutThoseOf(m_Scene);
            before.TakeOut(m_Entities->FindAdded());
            m_Entities->Added.insert(m_Entities->Added.end(), before.Added.begin(), before.Added.end());
        });

        return true;
    }
}
