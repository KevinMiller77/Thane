#include "Storage.h"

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
                scene = Scope<Storage>(new Storage({ Reach::ThisScene, Lifetime }));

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

    Storage::Storage(const StorageHome& home) : m_Home(home), m_Entities(CreateScope<StoredEntities>()) {
        m_Values.SetOnChange([home](const std::string& name, const Variables::Value* before, const Variables::Value* now) {
            KnownVariables::OnChange(home, name, before, now);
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
            storages.EveryScene.Reset();
            for (auto& [name, scene] : storages.Scenes)
                scene->Reset();
        });
    }

    bool Storage::IsWaitingInAScene(const std::string& id) {
        for (const auto& [lifetime, storages] : s_Storages) {
            for (const auto& [name, scene] : storages.Scenes) {
                if (scene->m_Entities->HasAdded(id))
                    return true;
            }
        }

        return false;
    }

    // With what the current scene would store if it was left now
    StorageSnapshot Storage::TakeSnapshot(Lifetime lifetime) {
        Scenes::StoreCurrent();

        const LifetimeStorages& storages = GetStorages(lifetime);
        YAML::Node data = storages.EveryScene.Save();
        for (const auto& [name, scene] : storages.Scenes) {
            YAML::Node saved = scene->Save();
            if (saved.size() > 0)
                data[Str::Scenes][name] = saved;
        }

        if (lifetime == Lifetime::Playthrough && Scenes::GetCurrent())
            data[Str::Entry] = StoredScene { Scenes::GetCurrentName(), Scenes::GetEntry() }.Save();

        return StorageSnapshot(lifetime, data);
    }

    void Storage::Restore(const StorageSnapshot& snapshot) {
        LifetimeStorages& storages = GetStorages(snapshot.GetLifetime());
        const YAML::Node& data = *snapshot.m_Data;

        KnownVariables::SendChangesAfter([&] {
            Reset(snapshot.GetLifetime());
            storages.EveryScene.Load(data);
            for (const auto& scene : data[Str::Scenes])
                storages.GetScene(scene.first.Scalar()).Load(scene.second);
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

    // Scripts may hold a part, so each one stays where it is
    void Storage::Reset() {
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

        m_Entities->Save(saved);
        return saved;
    }

    bool Storage::IsReadable(const YAML::Node& saved) {
        if (!saved.IsMap())
            return false;

        const YAML::Node values = saved[Str::Values], parts = saved[Str::Parts];
        return (IsMissing(values) || values.IsMap()) && (IsMissing(parts) || parts.IsMap()) && StoredEntities::IsReadable(saved);
    }

    // False if it is broken. Then nothing changes
    bool Storage::Load(const YAML::Node& saved) {
        if (!IsReadable(saved)) {
            LOG_ERR("[Storage] The saved data is broken, so it isn't loaded\n");
            return false;
        }

        KnownVariables::SendChangesAfter([&] {
            Reset();
            m_Values = Variables::Load(saved[Str::Values]);
            KnownVariables::WarnAboutLoaded(m_Home, m_Values);

            for (const auto& part : saved[Str::Parts])
                m_UnclaimedData[part.first.Scalar()] = YAML::Clone(part.second);

            for (auto& [type, part] : m_Parts)
                LoadUnclaimedData(part);

            *m_Entities = StoredEntities::Load(saved);
        });

        return true;
    }
}
