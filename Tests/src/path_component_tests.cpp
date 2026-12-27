#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Str( Entities   );
    Str( Components );
    Str( Path       );
    Str( Points     );
    Str( Track      );

    const Path Corner({ { 0.0f, 0.0f, 0.0f }, { 2.0f, 0.0f, 0.0f }, { 2.0f, 1.0f, 0.0f } });

    Ref<Scene> NewScene() {
        ComponentTypes::RegisterEngineTypes();

        return CreateRef<Scene>(RenderPassSpecification());
    }

    const Path& PathOf(Entity entity) { return entity.GetComponent<PathComponent>().GetPath(); }

    void CheckSame(const Vec3f& found, const Vec3f& expected) {
        CAPTURE(found.X);
        CAPTURE(found.Y);
        CAPTURE(found.Z);
        CHECK(Vec3f::Magnitude(found - expected) == doctest::Approx(0.0f).epsilon(0.0001));
    }
}

TEST_SUITE("PathComponent") {
    TEST_CASE("Moving, turning and enlarging the entity does the same to its path") {
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.AddComponent<PathComponent>(Corner);
        CHECK(PathOf(track).GetLength() == doctest::Approx(3.0f));

        auto& transform = track.GetComponent<TransformComponent>();
        transform.Translation = { 10.0f, 0.0f, 0.0f };
        transform.Rotation.Z = MATH_PI / 2.0f;
        transform.Scale = { 2.0f, 2.0f, 1.0f };

        const Path& path = PathOf(scene->FindEntity(Str::Track));
        CHECK(path.GetLength() == doctest::Approx(6.0f));
        CheckSame(path.GetPoints()[1], { 10.0f, 4.0f, 0.0f });
        CheckSame(path.GetPoint(5.0f), { 9.0f, 4.0f, 0.0f });
        CheckSame(path.GetDirection(1.0f), { 0.0f, 1.0f, 0.0f });
        CHECK(path.GetClosestDistance({ 0.0f, 4.0f, 0.0f }) == doctest::Approx(6.0f));
    }

    TEST_CASE("A path on a ship goes with it") {
        Ref<Scene> scene = NewScene();
        Entity ship = scene->CreateEntity("Ship"), track = scene->CreateEntity(Str::Track);
        track.SetParent(ship);
        track.AddComponent<PathComponent>(Corner);
        CheckSame(PathOf(track).GetPoint(1.0f), { 1.0f, 0.0f, 0.0f });

        ship.GetComponent<TransformComponent>().Translation = { 0.0f, 5.0f, 0.0f };
        CheckSame(PathOf(track).GetPoint(1.0f), { 1.0f, 5.0f, 0.0f });
    }

    TEST_CASE("Only turning or only enlarging counts too, for the entity and for its parent") {
        Ref<Scene> scene = NewScene();
        Entity ship = scene->CreateEntity("Ship"), track = scene->CreateEntity(Str::Track);
        track.SetParent(ship);
        track.AddComponent<PathComponent>(Corner);
        CheckSame(PathOf(track).GetPoint(1.0f), { 1.0f, 0.0f, 0.0f });

        track.GetComponent<TransformComponent>().Rotation.Z = MATH_PI / 2.0f;
        CheckSame(PathOf(track).GetPoint(1.0f), { 0.0f, 1.0f, 0.0f });

        track.GetComponent<TransformComponent>().Scale = { 3.0f, 3.0f, 1.0f };
        CheckSame(PathOf(track).GetPoint(3.0f), { 0.0f, 3.0f, 0.0f });
        CHECK(PathOf(track).GetLength() == doctest::Approx(9.0f));

        ship.GetComponent<TransformComponent>().Rotation.Z = MATH_PI / 2.0f;
        CheckSame(PathOf(track).GetPoint(3.0f), { -3.0f, 0.0f, 0.0f });

        track.GetComponent<TransformComponent>().InheritScale = true;
        ship.GetComponent<TransformComponent>().Scale = { 2.0f, 2.0f, 1.0f };
        CheckSame(PathOf(track).GetPoint(6.0f), { -6.0f, 0.0f, 0.0f });
        CHECK(PathOf(track).GetLength() == doctest::Approx(18.0f));
    }

    TEST_CASE("An entity can be mirrored, or have no size") {
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.AddComponent<PathComponent>(Corner);

        track.GetComponent<TransformComponent>().Scale = { -1.0f, 1.0f, 1.0f };
        CheckSame(PathOf(track).GetPoint(3.0f), { -2.0f, 1.0f, 0.0f });
        CheckSame(PathOf(track).GetDirection(1.0f), { -1.0f, 0.0f, 0.0f });

        track.GetComponent<TransformComponent>().Scale = { 0.0f, 0.0f, 0.0f };
        CHECK(PathOf(track).GetLength() == 0.0f);
        CHECK(PathOf(track).GetPoint(1.0f) == Vec3f());
        CHECK(PathOf(track).GetDirection(1.0f) == Vec3f());
        CHECK(PathOf(track).GetClosestDistance({ 1.0f, 1.0f, 0.0f }) == 0.0f);
    }

    TEST_CASE("A curve that is stretched in one direction keeps its form") {
        Path curve({ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { 5.0f, 0.0f, 0.0f } }, { .IsCurved = true });
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.AddComponent<PathComponent>(curve);
        track.GetComponent<TransformComponent>().Scale = { 3.0f, 1.0f, 1.0f };

        for (float distance = 0.0f; distance < curve.GetLength(); distance += 0.25f) {
            Vec3f stretched = curve.GetPoint(distance) * Vec3f(3.0f, 1.0f, 1.0f);
            CheckSame(PathOf(track).GetPoint(PathOf(track).GetClosestDistance(stretched)), stretched);
        }
    }

    TEST_CASE("Each path stays with its entity when others are removed or copied") {
        Ref<Scene> scene = NewScene();
        std::vector<Entity> tracks;
        for (int i = 0; i < 4; i++) {
            tracks.push_back(scene->CreateEntity(Str::Track));
            tracks[i].GetComponent<TransformComponent>().Translation.Y = (float)i;
            tracks[i].AddComponent<PathComponent>(Corner);
        }

        scene->RemoveEntity(tracks[0]);
        tracks[1].RemoveComponent<PathComponent>();
        CheckSame(PathOf(tracks[2]).GetPoint(0.0f), { 0.0f, 2.0f, 0.0f });
        CheckSame(PathOf(tracks[3]).GetPoint(0.0f), { 0.0f, 3.0f, 0.0f });

        tracks[3].GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 7.0f, 0.0f, 0.0f } });
        tracks[1].AddComponent<PathComponent>(tracks[3].GetComponent<PathComponent>());
        tracks[2].GetComponent<PathComponent>() = tracks[3].GetComponent<PathComponent>();
        CheckSame(PathOf(tracks[1]).GetPoint(7.0f), { 7.0f, 1.0f, 0.0f });
        CheckSame(PathOf(tracks[2]).GetPoint(7.0f), { 7.0f, 2.0f, 0.0f });
        CheckSame(PathOf(tracks[3]).GetPoint(7.0f), { 7.0f, 3.0f, 0.0f });
    }

    TEST_CASE("A copy that is kept or given back belongs to no entity") {
        Ref<Scene> scene = NewScene();
        Entity from = scene->CreateEntity("From"), to = scene->CreateEntity("To");
        from.GetComponent<TransformComponent>().Translation.Y = 1.0f;
        to.GetComponent<TransformComponent>().Translation.Y = 2.0f;
        from.AddComponent<PathComponent>(Corner);
        to.AddComponent<PathComponent>();

        PathComponent copy = from.GetComponent<PathComponent>();
        CheckSame(copy.GetPath().GetPoint(0.0f), { 0.0f, 0.0f, 0.0f });
        to.GetComponent<PathComponent>() = std::move(copy);
        CheckSame(PathOf(to).GetPoint(2.0f), { 2.0f, 2.0f, 0.0f });

        auto getCopy = [from]() mutable -> PathComponent { return from.GetComponent<PathComponent>(); };
        to.GetComponent<PathComponent>() = getCopy();
        CheckSame(PathOf(to).GetPoint(2.0f), { 2.0f, 2.0f, 0.0f });
        CheckSame(PathOf(from).GetPoint(2.0f), { 2.0f, 1.0f, 0.0f });
    }

    TEST_CASE("The entity can get another path") {
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.GetComponent<TransformComponent>().Translation.X = 1.0f;
        track.AddComponent<PathComponent>(Corner);
        CHECK(PathOf(track).GetLength() == doctest::Approx(3.0f));

        track.GetComponent<PathComponent>() = Path({ { 0.0f, 0.0f, 0.0f }, { 0.0f, 9.0f, 0.0f } });
        CheckSame(PathOf(track).GetPoint(9.0f), { 1.0f, 9.0f, 0.0f });
    }

    TEST_CASE("It is saved with the scene, as seen from the entity") {
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.GetComponent<TransformComponent>().Translation = { 5.0f, 5.0f, 0.0f };
        track.AddComponent<PathComponent>(Path(Corner.GetPoints(), { .IsCurved = true, .IsClosed = true }));

        YAML::Node data;
        SceneSerializer::Serialize(*scene, data);
        CHECK(data[Str::Entities][0][Str::Components][Str::Path][Str::Points].as<std::vector<Vec3f>>() == Corner.GetPoints());

        Ref<Scene> loaded = SceneSerializer::Deserialize(YAML::Load(YAML::Dump(data)));
        const Path& path = PathOf(loaded->FindEntity(Str::Track));
        CHECK(path.IsCurved());
        CHECK(path.IsClosed());
        CHECK(path.GetLength() == PathOf(track).GetLength());
        CHECK(path.GetPoints() == PathOf(track).GetPoints());
    }

    TEST_CASE("Curved and closed are saved each on its own") {
        for (bool isCurved : { true, false }) {
            PathComponent saved(Path(Corner.GetPoints(), { .IsCurved = isCurved, .IsClosed = !isCurved })), loaded;
            YAML::Node data;
            saved.Save(data);
            loaded.Load(data);

            CHECK(loaded.GetPath().IsCurved() == isCurved);
            CHECK(loaded.GetPath().IsClosed() == !isCurved);
        }
    }

    TEST_CASE("It can be written by hand") {
        PathComponent track;
        track.Load(YAML::Load("{ Points: [[0, 0, 0], [4, 0, 0], [4, 3, 0]], IsClosed: true }"));

        CHECK(track.GetPath().GetLength() == doctest::Approx(12.0f));
        CHECK_FALSE(track.GetPath().IsCurved());
    }

    TEST_CASE("A saved point that isn't a number is an error that names the entity") {
        Ref<Scene> scene = NewScene();
        scene->CreateEntity(Str::Track).AddComponent<PathComponent>(Corner);
        YAML::Node data;
        SceneSerializer::Serialize(*scene, data);
        data[Str::Entities][0][Str::Components][Str::Path][Str::Points][1][0] = ".nan";

        ErrorLog errors;
        Ref<Scene> loaded = SceneSerializer::Deserialize(YAML::Load(YAML::Dump(data)));
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find(Str::Track) != std::string::npos);
        CHECK(PathOf(loaded->FindEntity(Str::Track)).GetPoints().empty());
    }

    TEST_CASE("Without points it is one error, also when the entity moves") {
        Ref<Scene> scene = NewScene();
        Entity track = scene->CreateEntity(Str::Track);
        track.AddComponent<PathComponent>();

        ErrorLog errors;
        for (int i = 0; i < 3; i++) {
            track.GetComponent<TransformComponent>().Translation.X += 1.0f;
            PathOf(track).GetPoint(0.0f);
        }
        CHECK(errors.Errors.size() == 1);

        track.GetComponent<PathComponent>() = Path();
        PathOf(track).GetPoint(0.0f);
        CHECK(errors.Errors.size() == 2);
    }
}
