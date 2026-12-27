#include <places.h>

#include <carrying.h>
#include <opening.h>
#include <sounds.h>
#include <walking.h>

using namespace Thane;

namespace Demo {
    Str( MechanicStateMachine );
    Str( Camera               );

    Str( Bottle );

    Str( Planks );
    Str( Ledge  );
    Str( Rock   );
    Str( Walls  );

    static constexpr float ViewHeight = 11.25f;
    static constexpr float MapHeight = 12.0f;
    static constexpr float MapWidth = 20.0f;

    static constexpr float ExitDepth = 0.6f;
    static constexpr float ExitHeight = 2.4f;

    static const Vec4f HeroColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f FriendColor = { 0.55f, 0.8f, 1.0f, 1.0f };

    Entity FindByName(const std::string& name) {
        Scene* scene = Scenes::GetCurrent();
        for (entt::entity handle : scene->GetView<IdentityComponent>()) {
            if (Entity entity(handle, scene); entity.GetName() == name)
                return entity;
        }

        return {};
    }

    Entity FindPersistent(const std::string& name) {
        return Scenes::GetCurrent()->FindPersistent(name);
    }

    Entity FindCarried(const std::string& name) {
        Entity hero = FindPersistent(Str::Hero);
        if (!hero.HasComponent<ChildrenComponent>())
            return {};

        for (Entity child : hero.GetComponent<ChildrenComponent>().Children) {
            if (child.GetName() == name)
                return child;
        }

        return {};
    }

    // Also those that got a number, because their name was taken
    size_t CountCalled(const std::string& name) {
        Scene* scene = Scenes::GetCurrent();
        size_t count = 0;
        for (entt::entity handle : scene->GetView<IdentityComponent>())
            count += Entity(handle, scene).GetComponent<IdentityComponent>().WantedName == name ? 1 : 0;

        return count;
    }

    std::string GetIDText(Entity entity) {
        return entity ? entity.GetComponent<IdentityComponent>().ID.ToString() : "";
    }

    Vec2f GetPlace(Entity entity) {
        Vec3f place = entity.GetWorldTransform().Translation;
        return { place.X, place.Y };
    }

    void Place(Entity entity, const Vec2f& place) {
        entity.GetComponent<TransformComponent>().Translation = { place.X, place.Y, 0.0f };
    }

    void PutInto(Entity entity, Entity parent, const Vec2f& place) {
        entity.SetParent(parent);
        Place(entity, place);
        entity.GetComponent<SpriteRendererComponent>().SortOffset = -2.0f;

        if (parent.HasComponent<Openable>())
            PlayPutDown(entity);
        else
            PlayPickUp(entity);
    }

    void ShowSprite(Entity entity, const std::string& sprite) {
        entity.GetComponent<SpriteRendererComponent>().Sprite = AssetManager::Load<Sprite>(sprite + "Sprite");
    }

    Entity AddThing(Scene& scene, const std::string& name, const std::string& sprite, const Vec2f& place) {
        Entity thing = scene.CreateEntity(name);
        thing.AddComponent<SpriteRendererComponent>();
        thing.AddComponent<SpriteColliderComponent>();
        ShowSprite(thing, sprite);
        Place(thing, place);

        return thing;
    }

    static Entity AddLiftable(Scene& scene, const std::string& name, const std::string& sound, const Vec2f& place) {
        Entity thing = AddThing(scene, name, name, place);
        thing.AddComponent<Liftable>().Sound = sound;

        return thing;
    }

    static Entity AddPerson(Scene& scene, const std::string& name, const Vec2f& place, const Vec4f& color) {
        Entity person = scene.CreateEntity(name);
        person.AddComponent<SpriteRendererComponent>(color);
        person.AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(Str::MechanicStateMachine));
        person.AddComponent<NativeScriptComponent>().Bind<SoundOnNotify>();
        Place(person, place);

        return person;
    }

    static void AddDoor(Scene& scene, const std::string& side, bool isStart, const std::string& to) {
        const bool isWest = side == Str::West;

        Entity entryPoint = scene.CreateEntity(side);
        entryPoint.AddComponent<EntryPointComponent>(isStart);
        Place(entryPoint, isWest ? WestDoor : EastDoor);

        Entity exit = scene.CreateEntity("Exit" + side);
        exit.AddComponent<ExitTarget>(to, isWest ? Str::East : Str::West, isWest ? Vec2f(-1.0f, 0.0f) : Vec2f(1.0f, 0.0f));
        exit.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ isWest ? -ExitDepth : 0.0f, 0.0f }, { ExitDepth, ExitHeight }), CollisionTags::Trigger });
        exit.AddComponent<NativeScriptComponent>().Bind<LeaveThroughExit>();
        Place(exit, { isWest ? ExitDepth : MapWidth - ExitDepth, WestDoor.Y - ExitHeight * 0.5f });
    }

    // Each tileset has a map of its own, and all maps of a room lie on top of each other
    static void AddPlace(Scene& scene, const std::string& room, const std::vector<std::string>& sets) {
        for (const std::string& set : sets) {
            Entity map = scene.CreateEntity(room + set);
            map.AddComponent<TileMapComponent>(AssetManager::Load<TileMap>(room + set + "TileMap"));
            map.AddComponent<TileMapColliderComponent>();
            Place(map, { 0.0f, MapHeight });
        }

        Entity camera = scene.CreateEntity(Str::Camera);
        SceneCamera& view = camera.AddComponent<CameraComponent>().Camera;
        view.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        view.SetOrthographic(ViewHeight, -1.0f, 1.0f);
        Place(camera, { MapWidth * 0.5f, MapHeight - ViewHeight * 0.5f });
    }

    void BuildWorkshop(Scene& scene) {
        AddPlace(scene, Str::Workshop, { Str::Planks, Str::Oil, Str::Ledge, Str::Walls });
        AddDoor(scene, Str::West, false, Str::BoilerRoom);
        AddDoor(scene, Str::East, true, Str::Cave);

        AddPerson(scene, Str::Hero, { 9.0f, 6.0f }, HeroColor).AddComponent<PersistentComponent>(Str::Hero, Reach::EveryScene);
        AddPerson(scene, Str::Friend, { 14.0f, 8.0f }, FriendColor);

        AddOpenable(scene, Str::Chest, Str::Chest, { 3.0f, 8.0f }).AddComponent<PersistentComponent>();
        AddLiftable(scene, Str::Key, Str::Key, { 6.0f, 8.0f }).AddComponent<PersistentComponent>();

        AddLiftable(scene, Str::RedPotion, Str::Bottle, { 3.0f, 4.2f }).AddComponent<PersistentComponent>();
        AddLiftable(scene, Str::BluePotion, Str::Bottle, { 6.0f, 4.2f });

        Entity barrel = AddLiftable(scene, Str::Barrel, Str::Barrel, { 11.5f, 4.2f });
        barrel.GetComponent<Liftable>().FitsInChest = false;
        barrel.AddComponent<Hits>();
        barrel.AddComponent<NativeScriptComponent>().Bind<TakeHits>();
        barrel.AddComponent<PersistentComponent>();
    }

    void BuildCave(Scene& scene) {
        AddPlace(scene, Str::Cave, { Str::Planks, Str::Oil, Str::Rock });
        AddDoor(scene, Str::West, true, Str::Workshop);
        AddDoor(scene, Str::East, false, Str::BoilerRoom);

        AddLiftable(scene, Str::Key, Str::Key, { 6.0f, 8.0f }).AddComponent<PersistentComponent>();
        AddOpenable(scene, Str::Gate, Str::Gate, { 10.0f, 8.0f }).AddComponent<PersistentComponent>();
    }

    void BuildBoilerRoom(Scene& scene) {
        AddPlace(scene, Str::BoilerRoom, { Str::Planks, Str::Oil, Str::Ledge, Str::Rock, Str::Walls });
        AddDoor(scene, Str::West, true, Str::Cave);
        AddDoor(scene, Str::East, false, Str::Workshop);
    }
}
