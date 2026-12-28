#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <optional>
#include <random>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Events/EventListener.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>
#include <Scene/RegisterTypes.h>
#include <Scene/Scenes.h>
#include <Storage/Storage.h>
#include <Storage/StorageSnapshot.h>
#include <Utils/TextYAML.h>

using namespace Thane;

namespace {
    Str( Town     );
    Str( Forest   );
    Str( Clearing );
    Str( Gate     );
    Str( Cave     );
    Str( Den      );
    Str( Cellar   );
    Str( Camp     );
    Str( Attic    );

    Str( Hero     );
    Str( Wolf     );
    Str( Owl      );
    Str( Hat      );
    Str( Chest    );
    Str( Dog      );
    Str( Box      );
    Str( Gem      );

    Str( Health   );
    Str( Follows  );
    Str( Target   );

    struct Health { int Now = 100; };
    struct Follows { Entity Target; };

    struct EWolf : Entity {
        explicit EWolf(Entity entity) : Entity(entity) {}
    };

    void SaveFollows(Entity entity, YAML::Node& data) {
        if (entity.GetComponent<Follows>().Target.IsValid())
            data[Str::Target] = entity.GetComponent<Follows>().Target.GetComponent<IdentityComponent>().ID.ToString();
    }

    void LoadFollows(Entity entity, const YAML::Node& data) {
        if (data[Str::Target])
            entity.GetComponent<Follows>().Target = entity.GetScene()->FindEntity(Thane::GUID::FromString(ReadText(data[Str::Target])));
    }

    void AddFamily(Scene& scene) {
        Entity hero = scene.CreateEntity(Str::Hero);
        hero.AddComponent<Health>().Now = 80;
        hero.AddComponent<PersistentComponent>(Str::Hero, Reach::EveryScene);

        Entity hat = scene.CreateEntity(Str::Hat);
        hat.AddComponent<PersistentComponent>();
        hat.SetParent(hero);

        Entity wolf = scene.CreateEntity<EWolf>(Str::Wolf), owl = scene.CreateEntity(Str::Owl);
        for (Entity pet : { wolf, owl }) {
            pet.AddComponent<Health>().Now = pet == wolf ? 30 : 12;
            pet.AddComponent<Follows>().Target = hero;
            pet.AddComponent<PersistentComponent>(pet.GetName(), Reach::EveryScene);
        }
    }

    void AddEntryPoint(Scene& scene, const std::string& name, float x, bool isDefault) {
        Entity point = scene.CreateEntity(name);
        point.AddComponent<EntryPointComponent>(isDefault);
        point.GetComponent<TransformComponent>().Translation.X = x;
    }

    void BuildClearing(Scene& scene) {
        AddEntryPoint(scene, Str::Gate, 5.0f, true);
        AddEntryPoint(scene, Str::Cave, 9.0f, false);
        scene.CreateEntity(Str::Dog).AddComponent<Health>();
    }

    void BuildDen(Scene& scene) {
        for (const char* name : { Str::Wolf, Str::Owl }) {
            Entity pet = scene.CreateEntity(name);
            pet.AddComponent<Health>().Now = 1;
            pet.AddComponent<PersistentComponent>(name, Reach::EveryScene, name == Str::Wolf ? Lifetime::Playthrough : Lifetime::Profile);
        }

        Entity chest = scene.CreateEntity(Str::Chest);
        chest.AddComponent<Health>();
        chest.AddComponent<PersistentComponent>();
    }

    void BuildCellar(Scene& scene) {
        Entity chest = scene.CreateEntity(Str::Chest);
        chest.AddComponent<Health>();
        chest.AddComponent<PersistentComponent>(Str::Chest);
    }

    void BuildAttic(Scene& scene) {
        Entity box = scene.CreateEntity(Str::Box), gem = scene.CreateEntity(Str::Gem);
        for (Entity built : { box, gem })
            built.AddComponent<PersistentComponent>();

        box.GetComponent<TransformComponent>().Translation.X = 3.0f;
        box.GetComponent<TransformComponent>().Rotation.Z = MATH_PI;
        gem.GetComponent<TransformComponent>().Translation.X = 1.0f;
        gem.SetParent(box);
    }

    void BuildCamp(Scene& scene) {
        AddFamily(scene);
        Entity hero = scene.FindPersistent(Str::Hero), hat = hero.GetComponent<ChildrenComponent>().Children.front();

        for (const auto& [name, target] : { std::pair("Camera", hero), std::pair("Lamp", hat) }) {
            Entity watcher = scene.CreateEntity(name);
            watcher.AddComponent<Follows>().Target = target;
            watcher.AddComponent<PersistentComponent>();
        }
    }

    struct Game : EventListener<SceneEntered> {
        Game() {
            ComponentTypes::RegisterEngineTypes();
            ComponentTypes::Register<Health>(Str::Health);
            ComponentTypes::Register<Follows>(Str::Follows, SaveFollows, LoadFollows);
            RegisterType<EWolf>(Str::Wolf);

            Scenes::Use({ { Str::Town, AddFamily }, { Str::Forest, [](Scene&) {} }, { Str::Clearing, BuildClearing }, { Str::Den, BuildDen }, { Str::Camp, BuildCamp }, { Str::Cellar, BuildCellar }, { Str::Attic, BuildAttic } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            Scenes::Shutdown();
            Storage::Shutdown();
        }

        void OnEvent(const SceneEntered& entered) override {
            Arrived.clear();
            HeroX = Find(Str::Hero) ? GetX(Str::Hero) : 0.0f;
            for (Entity entity : entered.Arrived)
                Arrived.push_back(entity.GetName());
        }

        void GoTo(const std::string& scene, const std::string& entryPoint = "") {
            REQUIRE(Scenes::Switch(scene, { .EntryPoint = entryPoint }));
            Scenes::ApplySwitch();
        }

        static Entity Find(const std::string& name) { return Scenes::GetCurrent()->FindPersistent(name); }
        static float GetX(const std::string& name) { return Find(name).GetComponent<TransformComponent>().Translation.X; }
        static int GetHealth(const std::string& name) { return Find(name).GetComponent<Health>().Now; }
        static size_t CountEntities() { return Scenes::GetCurrent()->GetView<TransformComponent>().size(); }

        std::vector<std::string> Arrived;
        float HeroX = 0.0f;
    };

    using Names = std::vector<std::string>;

    bool IsIn(Entity entity, Entity other) {
        return entity && (entity == other || IsIn(entity.GetParent(), other));
    }

    std::vector<Entity> FindThings(Entity inside = {}) {
        std::vector<Entity> things;
        for (entt::entity handle : Scenes::GetCurrent()->GetView<PersistentComponent>()) {
            if (Entity thing(handle, Scenes::GetCurrent()); !inside || IsIn(thing, inside))
                things.push_back(thing);
        }

        return things;
    }

    bool Travels(Entity entity) {
        for (Entity one = entity; one; one = one.GetParent()) {
            if (one.HasComponent<PersistentComponent>() && one.GetComponent<PersistentComponent>().Reach == Reach::EveryScene)
                return true;
        }

        return false;
    }

    Thane::GUID GetID(Entity entity) { return entity.GetComponent<IdentityComponent>().ID; }

    void AddSavedIDs(const YAML::Node& entities, std::set<Thane::GUID>& ids) {
        for (const YAML::Node& entity : entities) {
            ids.insert(Thane::GUID::FromString(ReadText(entity["Id"])));
            AddSavedIDs(entity["Children"], ids);
        }
    }

    // How often each thing has to be there. Nothing if both are right, such as for a coin in a scene that was reset
    struct Expected {
        std::map<Thane::GUID, std::optional<int>> Counts;
        std::map<Thane::GUID, std::string> Builders;
        std::map<Thane::GUID, Thane::GUID> BuiltInside;
        std::set<std::string> ResetInThisVisit;
        std::set<Thane::GUID> RemovedInThisVisit;

        bool IsBuiltBy(const Thane::GUID& id, const std::string& scene) const { return Builders.contains(id) && Builders.at(id) == scene; }
        bool IsLostOnLeaving() const { return ResetInThisVisit.contains("") || ResetInThisVisit.contains(Scenes::GetCurrentName()); }

        void BeginVisit() {
            ResetInThisVisit.clear();
            RemovedInThisVisit.clear();
        }

        void Move(Entity entity) {
            for (Entity thing : FindThings(entity)) {
                if (IsLostOnLeaving() && !Builders.contains(GetID(thing)))
                    Counts[GetID(thing)] = std::nullopt;
            }
        }

        void Remove(Entity entity) {
            for (Entity thing : FindThings(entity)) {
                const auto builder = Builders.find(GetID(thing));
                const bool isKnown = !IsLostOnLeaving() && (builder == Builders.end() || !ResetInThisVisit.contains(builder->second));
                Counts[GetID(thing)] = isKnown ? std::optional(0) : std::nullopt;
                RemovedInThisVisit.insert(GetID(thing));
            }

            for (const auto& [id, place] : BuiltInside) {
                if (place == GetID(entity) && Counts.at(id) == 1)
                    Counts.at(id) = std::nullopt;
            }
        }

        void Reset(const std::string& scene) {
            Load(scene, YAML::Node(YAML::NodeType::Map));
        }

        void Load(const std::string& scene, const YAML::Node& saved) {
            ResetInThisVisit.insert(scene);
            std::set<Thane::GUID> added, removed;
            AddSavedIDs(saved["Added"], added);
            for (const YAML::Node& id : saved["Removed"])
                removed.insert(Thane::GUID::FromString(ReadText(id)));

            for (auto& [id, count] : Counts) {
                const bool isBuiltHere = IsBuiltBy(id, scene), isItsPlaceGone = BuiltInside.contains(id) && (removed.contains(BuiltInside.at(id)) || (!isBuiltHere && Counts.at(BuiltInside.at(id)) != 1));
                const bool wasRemovedBefore = count == 0 && !(IsLostOnLeaving() && RemovedInThisVisit.contains(id));
                if (added.contains(id) || (isBuiltHere && !removed.contains(id) && !isItsPlaceGone))
                    count = 1;
                else if ((count != 0 && isItsPlaceGone) || (!wasRemovedBefore && (isBuiltHere || !Builders.contains(id) || count == 0)))
                    count = std::nullopt;
            }
        }

        void ResetAll() {
            for (auto& [id, count] : Counts)
                count = Builders.contains(id) ? 1 : 0;
        }
    };
}

TEST_SUITE("Arriving entities") {
    TEST_CASE("A hero and two pets go through a switch, as the same entities") {
        Game game;
        CHECK(game.Arrived.empty());
        CHECK(Game::CountEntities() == 4);
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 25;
        Thane::GUID heroID = Game::Find(Str::Hero).GetComponent<IdentityComponent>().ID;

        for (const char* scene : { Str::Forest, Str::Town, Str::Town, Str::Forest }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl });
            CHECK(Game::CountEntities() == 4);
            CHECK(Game::GetHealth(Str::Hero) == 80);
            CHECK(Game::GetHealth(Str::Wolf) == 25);
            CHECK(Game::GetHealth(Str::Owl) == 12);

            Entity hero = Game::Find(Str::Hero);
            CHECK(hero.GetComponent<IdentityComponent>().ID == heroID);
            CHECK(hero.GetComponent<ChildrenComponent>().Children.size() == 1);
            CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == hero);
            CHECK(Game::Find(Str::Wolf).Is<EWolf>());
            CHECK(Game::Find(Str::Owl).GetComponent<Follows>().Target == hero);
        }
    }

    TEST_CASE("One that waits is found again, and nowhere else") {
        Game game;
        game.GoTo(Str::Forest);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;

        game.GoTo(Str::Town);
        CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
        CHECK_FALSE(Game::Find(Str::Wolf));

        game.GoTo(Str::Forest);
        CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
        CHECK(Game::GetHealth(Str::Wolf) == 7);
        CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == Game::Find(Str::Hero));

        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::EveryScene;
        game.GoTo(Str::Town);
        CHECK(Game::GetHealth(Str::Wolf) == 7);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("One that waits where the scene builds it is found again there, and nowhere else") {
        Game game;
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;

        for (int visit = 0; visit < 2; visit++) {
            game.GoTo(Str::Den);
            CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
            CHECK_FALSE(Game::Find(Str::Wolf));

            game.GoTo(Str::Town);
            CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
            CHECK(Game::GetHealth(Str::Wolf) == 7);
            CHECK(Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach == Reach::ThisScene);
        }

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Wolf));
        for (const char* scene : { Str::Den, Str::Town }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Wolf));
        }
    }

    TEST_CASE("A lifetime that the game changed counts on the next visit") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).GetComponent<PersistentComponent>().Lifetime = Lifetime::Run;
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;

        game.GoTo(Str::Town);
        game.GoTo(Str::Den);
        CHECK(Game::GetHealth(Str::Chest) == 1);
        CHECK(Game::Find(Str::Chest).GetComponent<PersistentComponent>().Lifetime == Lifetime::Run);

        game.GoTo(Str::Town);
        Storage::Reset(Lifetime::Run);
        game.GoTo(Str::Den);
        CHECK(Game::GetHealth(Str::Chest) == 100);
    }

    TEST_CASE("A scene that builds someone who came along doesn't get a second one") {
        for (bool isCarried : { false, true }) {
            CAPTURE(isCarried);
            Game game;
            if (isCarried)
                Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));

            game.GoTo(Str::Den);
            CHECK(Game::CountEntities() == 5);
            CHECK(Game::GetHealth(Str::Wolf) == 30);
            CHECK(Game::GetHealth(Str::Owl) == 12);
        }

        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find(Str::Owl));
    }

    TEST_CASE("What was carried and is put down stays there, and is built nowhere else") {
        Game game;
        Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Owl).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        Game::Find(Str::Owl).ClearParent();

        for (const char* scene : { Str::Town, Str::Den }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Owl));
        }

        game.GoTo(Str::Forest);
        CHECK(Game::Find(Str::Owl));
    }

    TEST_CASE("What the hero leaves behind is still there when the hero has moved on") {
        Game game;
        Game::Find(Str::Hat).ClearParent();
        Game::Find(Str::Hat).GetComponent<TransformComponent>().Translation.X = 3.0f;

        game.GoTo(Str::Forest);
        CHECK_FALSE(Game::Find(Str::Hat));
        game.GoTo(Str::Town);
        CHECK(Game::CountEntities() == 4);
        CHECK(Game::Find(Str::Hat).GetComponent<TransformComponent>().Translation.X == 3.0f);
        CHECK_FALSE(Game::Find(Str::Hat).GetParent());
    }

    TEST_CASE("What is carried or used up doesn't take away what has the same name in another scene") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));

        game.GoTo(Str::Cellar);
        CHECK(Game::CountEntities() == 6);
        CHECK(Game::GetHealth(Str::Chest) == 100);
        Entity carried = Game::Find("Chest1");
        CHECK(carried.GetParent() == Game::Find(Str::Hero));
        CHECK(carried.GetComponent<Health>().Now == 1);
        Scenes::GetCurrent()->RemoveEntity(carried);

        for (const char* scene : { Str::Den, Str::Cellar }) {
            game.GoTo(scene);
            CHECK(Game::Find(Str::Chest).IsValid() == (scene == Str::Cellar));
        }
    }

    TEST_CASE("One that got a number in one scene has its own name again in the next") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Cellar);
        REQUIRE(Game::Find("Chest1"));

        for (const char* scene : { Str::Forest, Str::Cellar, Str::Den }) {
            game.GoTo(scene);
            CHECK(Game::Find("Chest1").IsValid() == (scene == Str::Cellar));
            CHECK(Game::Find(Str::Chest).IsValid());
        }
    }

    TEST_CASE("Only the scene that builds something notes that it is gone, and what was made leaves no note") {
        Game game;
        game.GoTo(Str::Den);
        Entity hero = Game::Find(Str::Hero), potion = Scenes::GetCurrent()->CreateEntity("Potion");
        potion.AddComponent<PersistentComponent>();
        potion.SetParent(hero);
        Game::Find(Str::Chest).SetParent(hero);

        game.GoTo(Str::Forest);
        for (const char* used : { "Potion", Str::Chest })
            Scenes::GetCurrent()->RemoveEntity(Game::Find(used));

        game.GoTo(Str::Town);
        CHECK_FALSE(Storage::Get(Lifetime::Playthrough).Save()["Removed"]);
        CHECK_FALSE(Storage::GetForScene(Str::Forest, Lifetime::Playthrough).Save()["Removed"]);
        CHECK(Storage::GetForScene(Str::Den, Lifetime::Playthrough).Save()["Removed"].size() == 1);
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find(Str::Chest));
    }

    TEST_CASE("One that joins during play is there once when it comes home") {
        Game game;
        game.GoTo(Str::Clearing);
        for (entt::entity handle : Scenes::GetCurrent()->GetView<Health>()) {
            if (Entity entity(handle, Scenes::GetCurrent()); entity.GetName() == Str::Dog)
                entity.AddComponent<PersistentComponent>(Str::Dog, Reach::EveryScene);
        }

        for (const char* scene : { Str::Forest, Str::Clearing, Str::Forest }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl, Str::Dog });
            CHECK(Game::CountEntities() == (scene == Str::Forest ? 5 : 7));
        }

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Dog));
        game.GoTo(Str::Clearing);
        CHECK(Game::CountEntities() == 6);
    }

    TEST_CASE("One that died can be made again on entry") {
        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (entered.Scene.FindPersistent(Str::Owl))
                return;

            Entity owl = entered.Scene.CreateEntity(Str::Owl);
            owl.AddComponent<Health>().Now = 50;
            owl.AddComponent<PersistentComponent>(Str::Owl, Reach::EveryScene);
        });

        for (const char* scene : { Str::Den, Str::Forest, Str::Town }) {
            game.GoTo(scene);
            REQUIRE(Game::Find(Str::Owl));
            CHECK(Game::GetHealth(Str::Owl) == (scene == Str::Den ? 50 : 49));
            Game::Find(Str::Owl).GetComponent<Health>().Now = 49;
        }

        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("Who waits in a scene is still there after that scene was reset") {
        for (bool isBuiltThere : { false, true }) {
            for (bool isResetWhileOn : { false, true }) {
                CAPTURE(isBuiltThere);
                CAPTURE(isResetWhileOn);
                Game game;
                const char* place = isBuiltThere ? Str::Town : Str::Den;
                game.GoTo(place);
                Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
                Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;
                if (isResetWhileOn)
                    Storage::GetForScene(place, Lifetime::Playthrough).Reset();
                game.GoTo(Str::Forest);

                for (int visit = 0; visit < 2; visit++) {
                    if (!isResetWhileOn)
                        Storage::GetForScene(place, Lifetime::Playthrough).Reset();
                    CHECK_FALSE(Game::Find(Str::Wolf));
                    game.GoTo(place);
                    REQUIRE(Game::Find(Str::Wolf));
                    CHECK(Game::GetHealth(Str::Wolf) == 7);
                    CHECK(Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach == Reach::ThisScene);
                    game.GoTo(Str::Forest);
                }
            }
        }
    }

    TEST_CASE("A reset of a scene takes what belongs to it, and not who sits in that") {
        Game game;
        game.GoTo(Str::Den);
        Entity bag = Scenes::GetCurrent()->CreateEntity("Bag");
        bag.AddComponent<PersistentComponent>();
        bag.GetComponent<TransformComponent>().Translation.X = 4.0f;
        Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Owl).GetComponent<TransformComponent>().Translation.X = 1.0f;
        Game::Find(Str::Owl).SetParent(bag);
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;

        for (const char* scene : { Str::Forest, Str::Den, Str::Forest })
            game.GoTo(scene);
        Storage::GetForScene(Str::Den, Lifetime::Playthrough).Reset();
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find("Bag"));
        CHECK(Game::GetHealth(Str::Chest) == 100);
        CHECK(Game::GetX(Str::Owl) == 5.0f);

        Storage::Reset(Lifetime::Playthrough);
        game.GoTo(Str::Town);
        CHECK_FALSE(Storage::GetForScene(Str::Den, Lifetime::Playthrough).Save()["Added"]);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("Who waits in another scene isn't built a second time, whichever scenes were reset, until they are gone") {
        for (const Names& reset : { Names { Str::Den }, Names { Str::Den, Str::Cellar }, Names { Str::Cellar, Str::Den } }) {
            CAPTURE(reset.size());
            Game game;
            game.GoTo(Str::Den);
            const Thane::GUID id = Game::Find(Str::Chest).GetComponent<IdentityComponent>().ID;
            Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
            Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
            game.GoTo(Str::Cellar);
            Scenes::GetCurrent()->FindEntity(id).ClearParent();
            game.GoTo(Str::Forest);

            for (int day = 0; day < 2; day++) {
                for (const std::string& scene : reset)
                    Storage::GetForScene(scene, Lifetime::Playthrough).Reset();
                game.GoTo(Str::Den);
                CHECK_FALSE(Game::Find(Str::Chest));
                game.GoTo(Str::Cellar);
                REQUIRE(Scenes::GetCurrent()->FindEntity(id));
                CHECK(Scenes::GetCurrent()->FindEntity(id).GetComponent<Health>().Now == 1);
            }

            Scenes::GetCurrent()->RemoveEntity(Scenes::GetCurrent()->FindEntity(id));
            game.GoTo(Str::Den);
            CHECK_FALSE(Game::Find(Str::Chest));
            game.GoTo(Str::Forest);
            Storage::GetForScene(Str::Den, Lifetime::Playthrough).Reset();
            game.GoTo(Str::Den);
            CHECK(Game::GetHealth(Str::Chest) == 100);
        }
    }

    TEST_CASE("One of every scene that waits isn't built again when only those of every scene are reset") {
        Game game;
        game.GoTo(Str::Forest);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        game.GoTo(Str::Clearing);

        Storage::Get(Lifetime::Playthrough).Reset();
        game.GoTo(Str::Town);
        CHECK(Game::Find(Str::Hero));
        CHECK_FALSE(Game::Find(Str::Wolf));
        game.GoTo(Str::Forest);
        CHECK(Game::Find(Str::Wolf));
    }

    TEST_CASE("What is loaded for one scene while it is on stays, and who is there now isn't there twice") {
        Game game;
        game.GoTo(Str::Den);
        Entity key = Scenes::GetCurrent()->CreateEntity("Key"), coin = Scenes::GetCurrent()->CreateEntity("Coin");
        for (Entity made : { key, coin })
            made.AddComponent<PersistentComponent>();
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
        game.GoTo(Str::Forest);
        const YAML::Node saved = YAML::Clone(Storage::GetForScene(Str::Den, Lifetime::Playthrough).Save());

        game.GoTo(Str::Den);
        Scenes::GetCurrent()->RemoveEntity(Game::Find("Key"));
        Game::Find("Coin").SetParent(Game::Find(Str::Hero));
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;
        Game::Find(Str::Chest).GetComponent<Health>().Now = 50;
        REQUIRE(Storage::GetForScene(Str::Den, Lifetime::Playthrough).Load(saved));

        for (int visit = 0; visit < 2; visit++) {
            game.GoTo(Str::Den);
            CHECK(Game::Find("Key"));
            CHECK(Game::Find("Coin").GetParent() == Game::Find(Str::Hero));
            CHECK(Game::GetHealth(Str::Wolf) == 7);
            CHECK(Game::GetHealth(Str::Chest) == 1);
            CHECK(Game::CountEntities() == 7);
        }
    }

    TEST_CASE("In an older save, one can be inside something that was made there, and stays when that is reset") {
        Game game;
        game.GoTo(Str::Den);
        Entity bag = Scenes::GetCurrent()->CreateEntity("Bag"), pocket = Scenes::GetCurrent()->CreateEntity("Pocket");
        bag.AddComponent<PersistentComponent>();
        bag.GetComponent<TransformComponent>().Translation.X = 4.0f;
        pocket.GetComponent<TransformComponent>().Translation.X = 2.0f;
        pocket.SetParent(bag);
        Entity ring = Scenes::GetCurrent()->CreateEntity("Ring");
        ring.AddComponent<PersistentComponent>();
        ring.GetComponent<TransformComponent>().Translation.X = 1.0f;
        ring.SetParent(pocket);
        game.GoTo(Str::Forest);

        Storage& den = Storage::GetForScene(Str::Den, Lifetime::Playthrough);
        YAML::Node saved = YAML::Clone(den.Save());
        YAML::Node inside = saved["Added"][0]["Children"][0]["Children"][0];
        REQUIRE(ReadText(inside["Name"]) == "Ring");
        inside["Components"]["Persistent"]["BuiltIn"] = Str::Town;
        REQUIRE(den.Load(saved));

        den.Reset();
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find("Bag"));
        REQUIRE(Game::Find("Ring"));
        CHECK(Game::GetX("Ring") == 7.0f);
    }

    TEST_CASE("One that begins to wait while those of every scene are reset is there once") {
        Game game;
        game.GoTo(Str::Forest);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Storage::Get(Lifetime::Playthrough).Reset();

        game.GoTo(Str::Town);
        CHECK(Game::Find(Str::Hero));
        CHECK_FALSE(Game::Find(Str::Wolf));
        game.GoTo(Str::Forest);
        CHECK(Game::GetHealth(Str::Wolf) == 30);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("What was carried away since one scene was saved stays where it is when that is loaded") {
        for (bool isOn : { false, true }) {
            CAPTURE(isOn);
            Game game;
            game.GoTo(Str::Den);
            const Thane::GUID id = Game::Find(Str::Chest).GetComponent<IdentityComponent>().ID;
            Storage& den = Storage::GetForScene(Str::Den, Lifetime::Playthrough);
            Storage::TakeSnapshot(Lifetime::Playthrough);
            const YAML::Node saved = YAML::Clone(den.Save());

            Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
            game.GoTo(Str::Cellar);
            Scenes::GetCurrent()->FindEntity(id).ClearParent();
            game.GoTo(isOn ? Str::Den : Str::Forest);
            REQUIRE(den.Load(saved));

            for (int visit = 0; visit < 2; visit++) {
                game.GoTo(Str::Forest);
                game.GoTo(Str::Den);
                CHECK_FALSE(Scenes::GetCurrent()->FindEntity(id));
                game.GoTo(Str::Cellar);
                CHECK(Scenes::GetCurrent()->FindEntity(id));
            }
        }
    }

    TEST_CASE("Who waits in a scene is still there when an older state of it is loaded, and what somebody has in their hand isn't there again") {
        Game game;
        game.GoTo(Str::Den);
        Scenes::GetCurrent()->CreateEntity("Coin").AddComponent<PersistentComponent>();
        game.GoTo(Str::Forest);
        Storage& den = Storage::GetForScene(Str::Den, Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(den.Save());

        game.GoTo(Str::Den);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find("Coin").SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        REQUIRE(den.Load(saved));

        for (const char* scene : { Str::Town, Str::Den, Str::Forest, Str::Den }) {
            game.GoTo(scene);
            CHECK((bool)Game::Find(Str::Wolf) == (scene == Str::Den));
            CHECK(Game::Find("Coin").GetParent() == Game::Find(Str::Hero));
            CHECK_FALSE(Game::Find("Coin1"));
        }
    }

    TEST_CASE("One scene that was saved while its chest was away builds it again if it is nowhere else any more") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Cellar);
        Game::Find(Str::Hero).GetComponent<ChildrenComponent>().Children.back().ClearParent();
        game.GoTo(Str::Forest);
        Storage& den = Storage::GetForScene(Str::Den, Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(den.Save());

        Storage::Reset(Lifetime::Playthrough);
        REQUIRE(den.Load(saved));
        game.GoTo(Str::Town);
        game.GoTo(Str::Den);
        CHECK(Game::Find(Str::Chest));
    }

    TEST_CASE("What lies in a bag stays where it is when a load takes only the bag away") {
        Game game;
        game.GoTo(Str::Den);
        Entity bag = Scenes::GetCurrent()->CreateEntity("Bag"), coin = Scenes::GetCurrent()->CreateEntity("Coin");
        for (Entity made : { bag, coin })
            made.AddComponent<PersistentComponent>();
        bag.GetComponent<TransformComponent>().Translation.X = 4.0f;
        coin.GetComponent<TransformComponent>().Translation.X = 1.0f;
        coin.SetParent(bag);
        game.GoTo(Str::Forest);
        Storage& den = Storage::GetForScene(Str::Den, Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(den.Save());

        game.GoTo(Str::Den);
        Game::Find("Coin").ClearParent();
        Game::Find("Bag").SetParent(Game::Find(Str::Hero));
        REQUIRE(den.Load(saved));
        for (const char* scene : { Str::Forest, Str::Den }) {
            game.GoTo(scene);
            CHECK(Game::Find("Bag").GetParent() == Game::Find(Str::Hero));
        }
        REQUIRE(Game::Find("Coin"));
        CHECK(Game::GetX("Coin") == 5.0f);
    }

    TEST_CASE("What is built in the hand of the hero is built with them, so a reset of the scene leaves it where it lies") {
        Game game;
        Game::Find(Str::Hat).ClearParent();
        game.GoTo(Str::Forest);
        Storage::GetForScene(Str::Town, Lifetime::Playthrough).Reset();
        for (const char* scene : { Str::Camp, Str::Town }) {
            game.GoTo(scene);
            CHECK((bool)Game::Find(Str::Hat) == (scene == Str::Town));
        }

        Storage::Get(Lifetime::Playthrough).Reset();
        game.GoTo(Str::Camp);
        CHECK(Game::Find(Str::Hero));
        CHECK_FALSE(Game::Find(Str::Hat));
        game.GoTo(Str::Town);
        CHECK_FALSE(Game::Find(Str::Hat).GetParent());
    }

    TEST_CASE("What changed hands in this visit is known when a storage is loaded") {
        for (const bool isUsedUp : { false, true }) {
            CAPTURE(isUsedUp);
            Game game;
            game.GoTo(Str::Cellar);
            Entity coin = Scenes::GetCurrent()->CreateEntity("Coin");
            coin.AddComponent<PersistentComponent>();
            coin.SetParent(Game::Find(Str::Hero));
            game.GoTo(Str::Forest);
            Storage& all = Storage::Get(Lifetime::Playthrough);
            const YAML::Node saved = YAML::Clone(all.Save());

            game.GoTo(Str::Cellar);
            Game::Find("Coin").ClearParent();
            game.GoTo(Str::Forest);
            game.GoTo(Str::Cellar);
            if (isUsedUp)
                Scenes::GetCurrent()->RemoveEntity(Game::Find("Coin"));
            else
                Game::Find("Coin").SetParent(Game::Find(Str::Hero));

            REQUIRE(all.Load(saved));
            for (const char* scene : { Str::Forest, Str::Cellar }) {
                game.GoTo(scene);
                CHECK(Game::Find("Coin"));
            }
        }
    }

    TEST_CASE("What was used up elsewhere is built again if its scene was reset after that, in the same visit") {
        Game game;
        game.GoTo(Str::Cellar);
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Chest));
        Storage::GetForScene(Str::Cellar, Lifetime::Playthrough).Reset();

        game.GoTo(Str::Cellar);
        CHECK(Game::Find(Str::Chest));
    }

    TEST_CASE("What is built in a box is there without it, while the box is elsewhere") {
        Game game;
        game.GoTo(Str::Attic);
        Entity box = Game::Find(Str::Box);
        Game::Find(Str::Gem).ClearParent();
        box.SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Cellar);
        Game::Find(Str::Box).ClearParent();
        game.GoTo(Str::Forest);
        Storage::GetForScene(Str::Attic, Lifetime::Playthrough).Reset();

        for (int visit = 0; visit < 2; visit++) {
            game.GoTo(Str::Attic);
            CHECK_FALSE(Game::Find(Str::Box));
            REQUIRE(Game::Find(Str::Gem));
            CHECK(Game::GetX(Str::Gem) == doctest::Approx(2.0f));
            game.GoTo(Str::Cellar);
            CHECK(Game::Find(Str::Box));
        }
    }

    TEST_CASE("What was moved in its box stands there without it too, when an older state is loaded") {
        Game game;
        game.GoTo(Str::Attic);
        Game::Find(Str::Gem).GetComponent<TransformComponent>().Translation.X = 2.0f;
        game.GoTo(Str::Forest);
        Storage& attic = Storage::GetForScene(Str::Attic, Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(attic.Save());

        game.GoTo(Str::Attic);
        Game::Find(Str::Gem).ClearParent();
        Game::Find(Str::Box).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Cellar);
        Game::Find(Str::Box).ClearParent();
        REQUIRE(attic.Load(saved));

        for (int visit = 0; visit < 2; visit++) {
            game.GoTo(Str::Attic);
            REQUIRE(Game::Find(Str::Gem));
            CHECK_FALSE(Game::Find(Str::Gem).GetParent());
            CHECK(Game::GetX(Str::Gem) == doctest::Approx(1.0f));
            game.GoTo(Str::Forest);
        }
    }

    TEST_CASE("What is built in someone who came back without it is in them again") {
        Game game;
        Game::Find(Str::Hat).GetComponent<PersistentComponent>().Lifetime = Lifetime::Run;
        game.GoTo(Str::Forest);
        Storage::Reset(Lifetime::Run);
        game.GoTo(Str::Attic);
        Game::Find(Str::Hero).GetComponent<TransformComponent>().Translation.X = 50.0f;
        Game::Find(Str::Gem).ClearParent();
        Game::Find(Str::Box).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Town);
        Storage::GetForScene(Str::Attic, Lifetime::Playthrough).Reset();

        for (const char* scene : { Str::Town, Str::Attic, Str::Forest }) {
            game.GoTo(scene);
            CHECK(Game::Find(Str::Box).GetParent() == Game::Find(Str::Hero));
            REQUIRE(Game::Find(Str::Hat));
            CHECK(Game::Find(Str::Hat).GetParent() == Game::Find(Str::Hero));
            REQUIRE((bool)Game::Find(Str::Gem) == (scene != Str::Town));
            if (scene != Str::Town) {
                CHECK(Game::Find(Str::Gem).GetParent() == Game::Find(Str::Box));
                CHECK(Game::GetX(Str::Gem) == 1.0f);
            }
        }
    }

    TEST_CASE("What was put into a box from another scene is only in that, when that scene is loaded in the same visit") {
        Game game;
        game.GoTo(Str::Attic);
        Game::Find(Str::Box).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        Storage& forest = Storage::GetForScene(Str::Forest, Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(forest.Save());

        Game::Find(Str::Box).ClearParent();
        Entity coin = Scenes::GetCurrent()->CreateEntity("Coin");
        coin.AddComponent<PersistentComponent>();
        coin.SetParent(Game::Find(Str::Box));
        REQUIRE(forest.Load(saved));

        for (const char* scene : { Str::Cellar, Str::Forest, Str::Cellar, Str::Forest })
            game.GoTo(scene);
        REQUIRE(Game::Find("Coin"));
        CHECK(Game::Find("Coin").GetParent() == Game::Find(Str::Box));
        CHECK_FALSE(Game::Find("Coin1"));
    }

    TEST_CASE("Who is back by a load isn't noted as gone any more") {
        Game game;
        game.GoTo(Str::Cellar);
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        Storage& all = Storage::Get(Lifetime::Playthrough);
        const YAML::Node saved = YAML::Clone(all.Save());

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Chest));
        game.GoTo(Str::Forest);
        REQUIRE(all.Load(saved));
        all.Reset();
        game.GoTo(Str::Cellar);
        CHECK(Game::Find(Str::Chest));
    }

    TEST_CASE("Whatever is carried, dropped, made, removed, reset, saved and loaded, in any order, everyone is there exactly once") {
        const Names scenes = { Str::Town, Str::Cellar, Str::Camp, Str::Attic, Str::Forest };
        const auto getStorage = [](const std::string& scene) -> Storage& {
            return scene.empty() ? Storage::Get(Lifetime::Playthrough) : Storage::GetForScene(scene, Lifetime::Playthrough);
        };
        const auto countAll = [&](Game& game, Expected& expected) {
            std::map<Thane::GUID, int> counts;
            for (const std::string& scene : scenes) {
                game.GoTo(scene);
                for (Entity thing : FindThings()) {
                    counts[GetID(thing)] += scene == scenes.back() || !Travels(thing) ? 1 : 0;
                    if (expected.Counts.contains(GetID(thing)))
                        continue;

                    expected.Builders[GetID(thing)] = Travels(thing) ? "" : scene;
                    if (thing.GetParent())
                        expected.BuiltInside[GetID(thing)] = GetID(thing.GetParent());
                }
            }

            expected.BeginVisit();
            return counts;
        };

        for (const uint32_t seed : { 3, 10, 12 }) {
            Game game;
            Expected expected;
            for (const auto& [id, count] : countAll(game, expected))
                expected.Counts[id] = count;
            REQUIRE(expected.Counts.size() == 9);

            std::mt19937 random(seed);
            const auto pick = [&](size_t count) { return (size_t)(random() % count); };
            std::map<std::string, YAML::Node> savedByScene;
            std::optional<StorageSnapshot> snapshot;
            Expected expectedInSnapshot;
            std::string steps, gone;
            for (int round = 0; round < 15; round++) {
                for (size_t step = 0, count = 1 + pick(9); step < count; step++) {
                    const std::vector<Entity> things = FindThings();
                    Entity thing = things.empty() ? Entity() : things[pick(things.size())], hero = Game::Find(Str::Hero);
                    const std::string scene = scenes[pick(scenes.size())], builder = thing && expected.Builders.contains(GetID(thing)) ? expected.Builders.at(GetID(thing)) : "";
                    const std::string storage = pick(3) == 0 ? scene : pick(3) == 0 ? gone : builder;
                    const size_t action = pick(11);
                    steps += std::to_string(action) + (action == 0 ? scene : action >= 6 && action != 10 ? storage : thing ? thing.GetName() : "") + " ";

                    if (action == 0) {
                        game.GoTo(scene);
                        expected.BeginVisit();
                    }
                    if (action == 1 && hero && thing && thing != hero) {
                        expected.Move(thing);
                        thing.SetParent(hero);
                    }
                    if (action == 2 && thing) {
                        expected.Move(thing);
                        thing.ClearParent();
                    }
                    if (action == 3 && thing && thing != hero && expected.Builders.contains(GetID(thing))) {
                        expected.Move(thing);
                        thing.GetComponent<PersistentComponent>().Reach = pick(2) == 0 ? Reach::ThisScene : Reach::EveryScene;
                    }
                    if (action == 4 && thing) {
                        expected.Remove(thing);
                        gone = builder;
                        Scenes::GetCurrent()->RemoveEntity(thing);
                    }
                    if (action == 5) {
                        Entity coin = Scenes::GetCurrent()->CreateEntity("Coin");
                        coin.AddComponent<PersistentComponent>();
                        expected.Counts[GetID(coin)] = expected.IsLostOnLeaving() ? std::nullopt : std::optional(1);
                    }
                    if (action == 6) {
                        getStorage(storage).Reset();
                        expected.Reset(storage);
                    }
                    if (action == 7 && pick(2) == 0) {
                        snapshot = Storage::TakeSnapshot(Lifetime::Playthrough);
                        expectedInSnapshot = expected;
                    } else if (action == 7) {
                        savedByScene[storage] = YAML::Clone(getStorage(storage).Save());
                    }
                    if (action == 8 && savedByScene.contains(storage)) {
                        REQUIRE(getStorage(storage).Load(savedByScene.at(storage)));
                        expected.Load(storage, savedByScene.at(storage));
                    }
                    if (action == 9 && pick(6) == 0) {
                        Storage::Reset(Lifetime::Playthrough);
                        expected.ResetAll();
                        expected.ResetInThisVisit.insert("");
                    } else if (action == 9 && snapshot && pick(3) == 0) {
                        Storage::Restore(*snapshot);
                        for (auto& [id, once] : expected.Counts)
                            once = expectedInSnapshot.Counts.contains(id) ? expectedInSnapshot.Counts.at(id) : 0;
                        expected.ResetInThisVisit.insert("");
                    }
                    if (Entity place = things.empty() ? Entity() : things[pick(things.size())]; action == 10 && thing && thing != hero && !IsIn(place, thing)) {
                        expected.Move(thing);
                        thing.SetParent(place);
                        steps += "into " + place.GetName() + " ";
                    }
                }

                CAPTURE(seed);
                CAPTURE(steps);
                steps += "| ";
                std::map<Thane::GUID, int> counts = countAll(game, expected);
                for (auto& [id, wanted] : expected.Counts) {
                    const std::string name = expected.Builders.contains(id) ? "built by " + expected.Builders.at(id) : "made";
                    CAPTURE(name);
                    REQUIRE(counts[id] == wanted.value_or(std::min(counts[id], 1)));
                    wanted = counts[id];
                }
            }
        }
    }

    TEST_CASE("Going back to a snapshot doesn't bring along who waits now") {
        Game game;
        game.GoTo(Str::Forest);
        const StorageSnapshot before = Storage::TakeSnapshot(Lifetime::Playthrough);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;

        Storage::Restore(before);
        for (const char* scene : { Str::Clearing, Str::Forest }) {
            game.GoTo(scene);
            CHECK(Game::GetHealth(Str::Wolf) == 30);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl });
        }
    }

    TEST_CASE("One that waits in another scene isn't made a second time on entry") {
        for (bool isCarried : { false, true }) {
            CAPTURE(isCarried);
            Game game;
            game.GoTo(Str::Forest);
            Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
            if (isCarried) {
                Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));
                Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
            }

            Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
                if (!entered.Scene.FindPersistent(Str::Owl))
                    entered.Scene.CreateEntity(Str::Owl).AddComponent<PersistentComponent>(Str::Owl, Reach::EveryScene);
            });

            game.GoTo(Str::Cellar);
            CHECK_FALSE(Game::Find(Str::Owl));
            game.GoTo(Str::Forest);
            CHECK(Game::GetHealth(Str::Owl) == 12);

            Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
            game.GoTo(Str::Cellar);
            CHECK(Game::Find(Str::Owl));
        }
    }

    TEST_CASE("What is made on entry isn't made again once it was carried away, used up or joined") {
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (Scenes::GetCurrentName() == Str::Clearing)
                entered.Scene.CreateEntity("Key").AddComponent<Health>();
        });

        for (bool isJoining : { false, true }) {
            for (bool isUsedUp : { false, true }) {
                CAPTURE(isJoining);
                CAPTURE(isUsedUp);
                Game game;
                game.GoTo(Str::Clearing);
                const size_t count = Game::CountEntities();
                auto findKey = [] {
                    for (entt::entity handle : Scenes::GetCurrent()->GetView<Health>()) {
                        if (Entity entity(handle, Scenes::GetCurrent()); entity.GetName() == "Key")
                            return entity;
                    }

                    return Entity();
                };

                findKey().AddComponent<PersistentComponent>("", isJoining ? Reach::EveryScene : Reach::ThisScene);
                if (!isJoining)
                    findKey().SetParent(Game::Find(Str::Hero));

                game.GoTo(Str::Forest);
                REQUIRE(findKey());
                if (isUsedUp)
                    Scenes::GetCurrent()->RemoveEntity(findKey());
                else if (!isJoining)
                    findKey().ClearParent();

                game.GoTo(Str::Clearing);
                CHECK(Game::CountEntities() == (isJoining && !isUsedUp ? count : count - 1));
            }
        }
    }

    TEST_CASE("Those that come along keep their names, and what is there gets a number") {
        Game game;
        game.GoTo(Str::Forest);
        Entity other = Scenes::GetCurrent()->CreateEntity("OtherWolf");
        other.AddComponent<Health>().Now = 1;
        other.AddComponent<PersistentComponent>("Sword");

        game.GoTo(Str::Town);
        Entity sword = Scenes::GetCurrent()->CreateEntity("Sword");
        sword.AddComponent<Health>().Now = 2;
        sword.AddComponent<PersistentComponent>("Sword", Reach::EveryScene);

        game.GoTo(Str::Forest);
        CHECK(Game::GetHealth("Sword") == 2);
        CHECK(Game::GetHealth("Sword1") == 1);
    }

    TEST_CASE("Resetting only what goes from scene to scene builds it again") {
        Game game;
        game.GoTo(Str::Forest);
        Storage::Get(Lifetime::Playthrough).Reset();
        game.GoTo(Str::Town);
        CHECK(Game::CountEntities() == 4);
        CHECK(Game::GetHealth(Str::Hero) == 80);
    }

    TEST_CASE("What the scene builds still links to those that come back") {
        Game game;
        for (const char* scene : { Str::Camp, Str::Forest, Str::Camp }) {
            game.GoTo(scene);
            CHECK(Game::CountEntities() == (scene == Str::Forest ? 4 : 6));
            CHECK(Game::GetHealth(Str::Wolf) == 30);
            if (scene == Str::Forest)
                continue;

            CHECK(Game::Find("Camera").GetComponent<Follows>().Target == Game::Find(Str::Hero));
            CHECK(Game::Find("Lamp").GetComponent<Follows>().Target == Game::Find(Str::Hat));
            CHECK(Game::Find(Str::Hat).GetParent() == Game::Find(Str::Hero));
        }

        CHECK_FALSE(Storage::GetForScene(Str::Camp, Lifetime::Playthrough).Save()["Changed"]);
    }

    TEST_CASE("Without its component, nothing is kept about it any more") {
        Game game;
        for (int visit = 0; visit < 3; visit++) {
            game.GoTo(Str::Den);
            CHECK(Game::GetHealth(Str::Chest) == (visit == 1 ? 1 : 100));
            Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
            if (visit == 1)
                Game::Find(Str::Chest).RemoveComponent<PersistentComponent>();
            game.GoTo(Str::Town);
        }
    }

    TEST_CASE("One that is gone is gone in every scene, until a new playthrough") {
        Game game;
        game.GoTo(Str::Forest);
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));

        for (const char* scene : { Str::Town, Str::Forest, Str::Town }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Owl));
            CHECK(Game::Find(Str::Wolf));
        }

        Storage::Reset(Lifetime::Playthrough);
        game.GoTo(Str::Town);
        CHECK(game.Arrived.empty());
        CHECK(Game::GetHealth(Str::Owl) == 12);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("A child can come along alone, from where it stood in the world") {
        Game game;
        Entity cart = Scenes::GetCurrent()->CreateEntity("Cart");
        cart.GetComponent<TransformComponent>().Translation.X = 10.0f;
        Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X = 2.0f;
        Game::Find(Str::Wolf).SetParent(cart);

        game.GoTo(Str::Forest);
        CHECK_FALSE(Game::Find(Str::Wolf).GetParent());
        CHECK(Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X == 12.0f);
    }

    TEST_CASE("A child comes along without its parent, also when that one is kept in its scene") {
        for (bool isMade : { true, false }) {
            CAPTURE(isMade);
            Game game;
            game.GoTo(Str::Den);
            Entity cart = isMade ? Scenes::GetCurrent()->CreateEntity("Cart") : Game::Find(Str::Chest);
            if (isMade)
                cart.AddComponent<PersistentComponent>();
            else
                cart.SetParent(Scenes::GetCurrent()->CreateEntity("Raft"));
            Game::Find(Str::Hero).SetParent(cart);

            game.GoTo(Str::Forest);
            CHECK(game.Arrived.size() == 3);
            CHECK(Game::Find(Str::Hero));

            game.GoTo(Str::Den);
            CHECK(Game::CountEntities() == (isMade ? 6 : 5));
            CHECK_FALSE(Game::Find(Str::Hero).GetParent());
        }
    }

    TEST_CASE("Those that arrive stand at the entry point before the game hears of it") {
        Game game;
        Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X = 2.0f;

        game.GoTo(Str::Clearing, Str::Cave);
        CHECK(game.HeroX == 9.0f);
        CHECK(Game::GetX(Str::Wolf) == 9.0f);

        game.GoTo(Str::Clearing);
        CHECK(game.HeroX == 5.0f);

        game.GoTo(Str::Forest);
        CHECK(game.HeroX == 5.0f);
    }

    TEST_CASE("Those that arrive keep their depth, and what lies on the screen its place") {
        Game game;
        const auto getPlace = [](const char* name) -> Vec3f& { return Game::Find(name).GetComponent<TransformComponent>().Translation; };
        getPlace(Str::Hero) = { 1.0f, 2.0f, 0.5f };
        getPlace(Str::Wolf) = { 1.0f, 2.0f, 0.4f };
        getPlace(Str::Owl) = { 3.0f, 4.0f, 0.3f };
        Game::Find(Str::Owl).AddComponent<ScreenOverlayComponent>();

        game.GoTo(Str::Clearing, Str::Cave);
        CHECK(getPlace(Str::Hero) == Vec3f(9.0f, 0.0f, 0.5f));
        CHECK(getPlace(Str::Wolf) == Vec3f(9.0f, 0.0f, 0.4f));
        CHECK(getPlace(Str::Owl) == Vec3f(3.0f, 4.0f, 0.3f));
        CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl });
    }

    TEST_CASE("A game can place those that arrive itself") {
        Game game;
        Scenes::SetPlacesArrivals(false);

        game.GoTo(Str::Clearing, Str::Cave);
        CHECK(game.HeroX == 0.0f);
    }

    TEST_CASE("What a pet carries comes with it, whatever it says itself") {
        Game game;
        Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));
        Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;

        for (const char* scene : { Str::Forest, Str::Town }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf });
            CHECK(Game::Find(Str::Owl).GetParent() == Game::Find(Str::Wolf));
            CHECK(Game::CountEntities() == 4);
        }
    }

    TEST_CASE("What a hero carries comes along in its place, however long it is kept") {
        for (Reach reach : { Reach::ThisScene, Reach::EveryScene }) {
            for (bool isInHand : { false, true }) {
                CAPTURE((int)reach);
                CAPTURE(isInHand);
                Game game;
                Entity medal = Scenes::GetCurrent()->CreateEntity("Medal"), parent = Game::Find(Str::Hero);
                if (isInHand) {
                    parent = Scenes::GetCurrent()->CreateEntity("Hand");
                    parent.SetParent(Game::Find(Str::Hero));
                }
                medal.AddComponent<PersistentComponent>("Medal", reach, Lifetime::Profile);
                medal.SetParent(parent);
                medal.GetComponent<TransformComponent>().Translation.X = 0.5f;

                for (const char* scene : { Str::Clearing, Str::Forest, Str::Town }) {
                    game.GoTo(scene);
                    CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl });
                    REQUIRE(Game::Find("Medal"));
                    CHECK(Game::Find("Medal").GetParent().GetName() == (isInHand ? "Hand" : Str::Hero));
                    CHECK(Game::GetX("Medal") == 0.5f);
                }
            }
        }
    }

    TEST_CASE("What the scene builds inside the hero and is kept longer is there after a new playthrough too") {
        Game game;
        Game::Find(Str::Hat).GetComponent<PersistentComponent>().Lifetime = Lifetime::Profile;
        Game::Find(Str::Hat).AddComponent<Health>().Now = 5;
        game.GoTo(Str::Forest);
        CHECK(Game::Find(Str::Hat).GetParent() == Game::Find(Str::Hero));

        Storage::Reset(Lifetime::Playthrough);
        game.GoTo(Str::Town);
        CHECK(Game::CountEntities() == 4);
        CHECK(Game::Find(Str::Hat).GetParent() == Game::Find(Str::Hero));
        CHECK(Game::GetHealth(Str::Hat) == 5);

        game.GoTo(Str::Forest);
        Game::Find(Str::Hat).ClearParent();
        game.GoTo(Str::Town);
        CHECK_FALSE(Game::Find(Str::Hat));
        game.GoTo(Str::Forest);
        CHECK(Game::GetHealth(Str::Hat) == 5);
    }

    TEST_CASE("What a hero carries waits for the next hero through a scene without one") {
        for (Reach reach : { Reach::ThisScene, Reach::EveryScene }) {
            CAPTURE((int)reach);
            Game game;
            Entity medal = Scenes::GetCurrent()->CreateEntity("Medal");
            medal.AddComponent<PersistentComponent>("Medal", reach, Lifetime::Profile);
            medal.AddComponent<Health>().Now = 5;
            medal.SetParent(Game::Find(Str::Hero));
            medal.GetComponent<TransformComponent>().Translation.X = 0.5f;
            game.GoTo(Str::Forest);

            REQUIRE(Scenes::Switch(Str::Clearing, { .NewPlaythrough = true }));
            Scenes::ApplySwitch();
            CHECK_FALSE(Game::Find(Str::Hero));
            REQUIRE(Game::Find("Medal"));
            CHECK_FALSE(Game::Find("Medal").GetParent());

            for (const char* scene : { Str::Den, Str::Town, Str::Forest }) {
                game.GoTo(scene);
                REQUIRE(Game::Find("Medal"));
                CHECK(Game::GetHealth("Medal") == 5);
                CHECK(Game::Find("Medal").GetParent() == Game::Find(Str::Hero));
                CHECK((scene == Str::Den || Game::GetX("Medal") == 0.5f));
            }

            Game::Find("Medal").ClearParent();
            Game::Find("Medal").GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
            game.GoTo(Str::Town);
            CHECK_FALSE(Game::Find("Medal"));
        }
    }

    TEST_CASE("Those that come along are written as YAML and read back") {
        Game game;
        game.GoTo(Str::Forest);
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        YAML::Node saved = YAML::Load(YAML::Dump(storage.Save()));
        CHECK(saved["Added"].size() == 3);

        Game::Find(Str::Hero).GetComponent<Health>().Now = 1;
        REQUIRE(storage.Load(saved));
        game.GoTo(Str::Town);
        CHECK(Game::GetHealth(Str::Hero) == 80);
        CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == Game::Find(Str::Hero));
    }
}
