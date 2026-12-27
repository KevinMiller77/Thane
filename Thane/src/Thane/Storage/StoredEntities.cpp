#include "StoredEntities.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Scene/SceneSerializer.h>
#include <Utils/GUID.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Changed );
    Str( Removed );
    Str( Added   );

    Str( Id       );
    Str( Children );

    Str( Components );
    Str( Persistent );
    Str( BuiltIn    );

    Str( Transform    );
    Str( Translation  );
    Str( Rotation     );
    Str( Scale        );
    Str( InheritScale );

    // Nothing for one without a component of its own, which is only a part of what it is in
    static std::optional<StoredThing> ReadThing(const YAML::Node& entity) {
        const YAML::Node components = entity[Str::Components];
        const YAML::Node persistent = components && components.IsMap() ? components[Str::Persistent] : YAML::Node();
        if (!persistent || !persistent.IsMap())
            return std::nullopt;

        const bool isBuilt = persistent[Str::BuiltIn].IsDefined();
        return StoredThing { ReadText(entity[Str::Id]), isBuilt ? std::optional(ReadText(persistent[Str::BuiltIn])) : std::nullopt };
    }

    static void AddThings(const YAML::Node& entity, std::set<StoredThing>& things) {
        if (const std::optional<StoredThing> thing = ReadThing(entity))
            things.insert(*thing);

        for (const YAML::Node& child : entity[Str::Children])
            AddThings(child, things);
    }

    // Also those inside of others
    std::set<StoredThing> StoredEntities::FindAdded() const {
        std::set<StoredThing> things;
        for (const YAML::Node& entity : Added)
            AddThings(entity, things);

        return things;
    }

    static TransformComponent ReadPlace(const YAML::Node& entity) {
        const YAML::Node saved = entity[Str::Components][Str::Transform];
        TransformComponent place;
        if (!saved)
            return place;

        place.Translation = saved[Str::Translation].as<Vec3f>(place.Translation);
        place.Rotation = saved[Str::Rotation].as<Vec3f>(place.Rotation);
        place.Scale = saved[Str::Scale].as<Vec3f>(place.Scale);
        place.InheritScale = saved[Str::InheritScale].as<bool>(place.InheritScale);

        return place;
    }

    static bool DoesGo(const YAML::Node& entity, bool isInOneThatStays, const StoredEntities::Goes& goes) {
        const std::optional<StoredThing> thing = ReadThing(entity);
        return thing ? goes(*thing, isInOneThatStays) : !isInOneThatStays;
    }

    static bool HasOneThatGoes(const YAML::Node& entity, const StoredEntities::Goes& goes) {
        const YAML::Node children = entity[Str::Children];
        return std::any_of(children.begin(), children.end(), [&](const YAML::Node& child) { return DoesGo(child, true, goes) || HasOneThatGoes(child, goes); });
    }

    static YAML::Node CopyInWorld(const YAML::Node& entity, const Mat4f& space) {
        YAML::Node copy = YAML::Clone(entity);
        if (YAML::Node transform = copy[Str::Components][Str::Transform]) {
            TransformComponent place = ReadPlace(entity);
            place.SetTransformation(space * place.GetTransformation());

            transform[Str::Translation] = place.Translation;
            transform[Str::Rotation] = place.Rotation;
            transform[Str::Scale] = place.Scale;
        }

        return copy;
    }

    static YAML::Node CopyWithoutThoseThatGo(const YAML::Node& entity, const Mat4f& space, const StoredEntities::Goes& goes, std::vector<YAML::Node>& loose);

    // What stays and is inside of one that goes is left where it stood in the world
    static void LeaveWhatIsInside(const YAML::Node& entity, const Mat4f& space, const StoredEntities::Goes& goes, std::vector<YAML::Node>& loose) {
        for (const YAML::Node& child : entity[Str::Children]) {
            const Mat4f childSpace = ReadPlace(entity).GetChildSpace(space, ReadPlace(child));
            if (DoesGo(child, false, goes))
                LeaveWhatIsInside(child, childSpace, goes, loose);
            else
                loose.push_back(CopyInWorld(CopyWithoutThoseThatGo(child, childSpace, goes, loose), childSpace));
        }
    }

    static YAML::Node CopyWithoutThoseThatGo(const YAML::Node& entity, const Mat4f& space, const StoredEntities::Goes& goes, std::vector<YAML::Node>& loose) {
        if (!HasOneThatGoes(entity, goes))
            return entity;

        YAML::Node children(YAML::NodeType::Sequence);
        for (const YAML::Node& child : entity[Str::Children]) {
            const Mat4f childSpace = ReadPlace(entity).GetChildSpace(space, ReadPlace(child));
            if (DoesGo(child, true, goes))
                LeaveWhatIsInside(child, childSpace, goes, loose);
            else
                children.push_back(CopyWithoutThoseThatGo(child, childSpace, goes, loose));
        }

        YAML::Node copy = YAML::Clone(entity);
        copy[Str::Children] = children;

        return copy;
    }

    void StoredEntities::TakeOut(const Goes& goes) {
        std::vector<YAML::Node> left;
        for (const YAML::Node& entity : Added) {
            if (DoesGo(entity, false, goes))
                LeaveWhatIsInside(entity, Mat4f(1.0f), goes, left);
            else
                left.push_back(CopyWithoutThoseThatGo(entity, Mat4f(1.0f), goes, left));
        }

        Added = std::move(left);
    }

    void StoredEntities::TakeOut(const std::set<StoredThing>& things) {
        TakeOut([&](const StoredThing& thing, bool isInOneThatStays) { return things.contains(thing); });
    }

    // Who came from elsewhere stays, with all that is in them: another scene builds them, or every scene does. What was made during play belongs to the scene it is in.
    // Nobody waits in the storage of every scene, which has no name. Who goes from scene to scene is built again by their own
    void StoredEntities::TakeOutThoseOf(const std::string& scene) {
        TakeOut([&](const StoredThing& thing, bool isInOneThatStays) { return !isInOneThatStays && (scene.empty() || !thing.BuiltIn || *thing.BuiltIn == scene); });
    }

    void StoredEntities::Save(YAML::Node& data) const {
        YAML::Node changed;
        for (const auto& [name, changes] : Changed)
            changed.force_insert(name, YAML::Clone(changes));
        if (!Changed.empty())
            data[Str::Changed] = changed;

        for (const std::string& id : Removed)
            data[Str::Removed].push_back(id);

        for (const YAML::Node& entity : Added)
            data[Str::Added].push_back(YAML::Clone(entity));
    }

    static bool HasReadableKeys(const YAML::Node& changed, const YAML::Node& removed) {
        return std::none_of(changed.begin(), changed.end(), [](const auto& entity) { return ReadText(entity.first).empty(); }) &&
               std::none_of(removed.begin(), removed.end(), [](const YAML::Node& id) { return !GUID::FromString(ReadText(id)).IsValid(); });
    }

    bool StoredEntities::IsReadable(const YAML::Node& data) {
        try {
            SceneSerializer::ThrowIfEntitiesBroken(data[Str::Added]);
        } catch (const YAML::Exception&) {
            return false;
        }

        const YAML::Node changed = data[Str::Changed], removed = data[Str::Removed];
        return (IsMissing(changed) || changed.IsMap()) && (IsMissing(removed) || removed.IsSequence()) && HasReadableKeys(changed, removed);
    }

    StoredEntities StoredEntities::Load(const YAML::Node& data) {
        StoredEntities entities;
        for (const auto& changed : data[Str::Changed])
            entities.Changed[changed.first.Scalar()] = YAML::Clone(changed.second);

        for (const YAML::Node& id : data[Str::Removed])
            entities.Removed.insert(ReadText(id));

        for (const YAML::Node& entity : data[Str::Added])
            entities.Added.push_back(YAML::Clone(entity));

        return entities;
    }
}
