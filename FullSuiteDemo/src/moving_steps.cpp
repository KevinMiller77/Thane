#include <director.h>
#include <show_things.h>
#include <walking.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Moving[] = "16. Moving things";
    }

    Str( ShowMoving );

    Str( Runner     );
    Str( Guest      );
    Str( Area       );
    Str( Eye        );
    Str( Curtain    );
    Str( FirstPost  );
    Str( LastPost   );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 3.0f;

    static constexpr float WallLeft = -0.15f;
    static constexpr float HalfRunner = 0.4f;
    static constexpr float OilLeft = 3.2f;

    using Heard = std::vector<std::string>;

    static float GetX(const std::string& name) {
        return GetPlace(FindByName(name)).X;
    }

    static std::vector<std::string> GetHitNames(const QueryFilter2D& filter) {
        const Vec2f from = GetPlace(FindByName(Str::Eye));

        std::vector<std::string> names;
        for (const Hit2D& hit : Scenes::GetCurrent()->GetPhysics().RaycastAll(from, from + Vec2f(7.0f, 0.0f), filter))
            names.push_back(hit.Owner.GetName());

        return names;
    }

    static void SetOilAnswer(CollisionAnswer answer) {
        CollisionTags tags = CollisionTags::GetCurrent();
        tags.SetAnswer(Str::Oil, CollisionTags::Body, answer);
        CollisionTags::Use(tags);
    }

    void Director::WriteMoving() {
        OpenScene({ Titles::Moving, "Boxes that move by a speed, walls, an area that notices, and a ray.", "scenes/Show/ShowMoving.thicket" }, Str::ShowMoving);
        WriteWallsAndAreas();
        WriteRaysAndTags();
        WriteTilesAndFrames();
    }

    void Director::WriteWallsAndAreas() {
        const Words wall = { Titles::Moving, "The red box runs into a wall. It has to stop there, not in it and not before it.", "mover.Velocity = { 6, 0 };" };
        Do(wall, 0.0f, [] { SetVelocity(Str::Runner, { 6.0f, 0.0f }); });
        Watch(wall, 1.5f);
        Check(wall, ReadSeconds, "A mover stops at the wall", [] { return IsNear(GetPlace(FindByName(Str::Runner)), { WallLeft - HalfRunner, 2.5f }); });

        const Words slide = { Titles::Moving, "Now it runs up and against the wall at once. It must slide along it.", "mover.Velocity = { 4, -2 };" };
        Do(slide, 0.0f, [] { SetVelocity(Str::Runner, { 4.0f, -2.0f }); });
        WaitFor(slide, MostSeconds, [] { return GetPlace(FindByName(Str::Runner)).Y < 1.5f; });
        Do(slide, 0.0f, [] { SetVelocity(Str::Runner, {}); });
        Check(slide, ReadSeconds, "It slides along the wall", [] {
            const Vec2f place = GetPlace(FindByName(Str::Runner));
            return place.Y < 1.5f && place.Y > 0.8f && IsNear(place.X, WallLeft - HalfRunner);
        });

        const Words area = { Titles::Moving, "The green box walks through the dark area, which writes down who comes and who leaves.", "void OnOverlapBegin( const Contact2D& contact ) override;" };
        Do(area, 0.0f, [] { SetVelocity(Str::Guest, { 4.0f, 0.0f }); });
        WaitFor(area, MostSeconds, [] { return GetX(Str::Guest) > -1.0f; });
        Check(area, ReadSeconds, "An area hears in and out, once each", [] { return HasHeard(Str::Area, { "in Guest", "out Guest" }); });

        const Words inside = { Titles::Moving, "The box is put into the area, and then removed in there. The area must hear both.", "scene.RemoveEntity( guest );" };
        Do(inside, 0.0f, [] {
            FindByName(Str::Area).GetScript<HearTouches>()->Forget();
            SetVelocity(Str::Guest, {});
            Place(FindByName(Str::Guest), GetPlace(FindByName(Str::Area)));
        });
        WaitFor(inside, MostSeconds, [] { return !GetHeard(Str::Area).empty(); });
        Do(inside, 1.0f, [] { Scenes::GetCurrent()->RemoveEntity(FindByName(Str::Guest)); });
        WaitFor(inside, MostSeconds, [] { return GetHeard(Str::Area).size() > 1; });
        Check(inside, ReadSeconds, "It hears who is removed inside", [] { return HasHeard(Str::Area, { "already in Guest", "out, removed" }); });
    }

    void Director::WriteRaysAndTags() {
        const Words ray = { Titles::Moving, "The yellow eye looks to the right, along two gray posts and a dark curtain.", "physics.RaycastAll( from, to, filter );" };
        Check(ray, ReadSeconds, "A ray hits the closest first", [] { return GetHitNames({}) == Heard { Str::FirstPost, Str::Curtain, Str::LastPost }; });
        Check(ray, ReadSeconds, "Its first hit is 1.3 away", [] {
            const Vec2f from = GetPlace(FindByName(Str::Eye));
            const std::optional<Hit2D> hit = Scenes::GetCurrent()->GetPhysics().Raycast(from, from + Vec2f(7.0f, 0.0f), {});
            return hit && IsNear(hit->Distance, 1.3f, 0.001f) && IsNear(hit->Direction, { -1.0f, 0.0f }, 0.001f);
        });
        Check(ray, ReadSeconds, "A filter leaves out other tags", [] { return GetHitNames({ CollisionTags::Trigger }) == Heard { Str::Curtain }; });
        Check(ray, ReadSeconds, "And whoever it is told to", [] { return GetHitNames({ {}, FindByName(Str::FirstPost) }) == Heard { Str::Curtain, Str::LastPost }; });

        const Words oil = { Titles::Moving, "The blue field is oil, and oil blocks whoever walks.", "" };
        Do(oil, 0.0f, [] {
            Place(FindByName(Str::Runner), { 1.2f, 2.5f });
            SetVelocity(Str::Runner, { 4.0f, 0.0f });
        });
        Watch(oil, 1.0f);
        Check(oil, ReadSeconds, "Oil blocks", [] { return IsNear(GetX(Str::Runner), OilLeft - HalfRunner) && HasHeard(Str::Oil, { "blocks Runner" }); });

        const Words notices = { Titles::Moving, "While they touch, the game changes the answer: now oil only notices.", "tags.SetAnswer( \"Oil\", \"Body\", CollisionAnswer::Overlap );" };
        Do(notices, 0.0f, [] { SetOilAnswer(CollisionAnswer::Overlap); });
        WaitFor(notices, MostSeconds, [] { return GetX(Str::Runner) > 6.0f; });
        Do(notices, 0.0f, [] { SetVelocity(Str::Runner, {}); });
        Check(notices, ReadSeconds, "The new answer counts at once", [] { return GetX(Str::Runner) > 6.0f; });
        Check(notices, ReadSeconds, "Both hear that the answer changed", [] { return HasHeard(Str::Oil, { "blocks Runner", "lets go", "in Runner", "out Runner" }); });
        Do(notices, 0.0f, [] { SetOilAnswer(CollisionAnswer::Block); });
    }

    void Director::WriteTilesAndFrames() {
        const Words tiles = { Titles::Moving, "The tiles of the workshop have shapes too. The hero walks up, to the ledge.", "map.AddComponent<TileMapColliderComponent>();" };
        const Ref<float> ledge = CreateRef<float>(0.0f);
        OpenScene(tiles, Str::Workshop);
        Do(tiles, 0.0f, [ledge] {
            const Entity hero = FindPersistent(Str::Hero);
            AddBody(hero);
            Place(hero, { 10.0f, 6.0f });

            const Vec2f from = GetPlace(hero);
            const std::optional<Hit2D> hit = Scenes::GetCurrent()->GetPhysics().Raycast(from, from + Vec2f(0.0f, 5.0f), { { CollisionTags::Solid }, hero });
            *ledge = hit ? hit->Point.Y : 0.0f;
            hero.GetComponent<MoverComponent2D>().Velocity = { 0.0f, WalkSpeed };
        });
        Watch(tiles, 2.0f);
        Check(tiles, ReadSeconds, "Tiles stop the hero", [ledge] {
            static constexpr float TopOfFeet = 0.3f;
            const Entity hero = FindPersistent(Str::Hero);
            hero.GetComponent<MoverComponent2D>().Velocity = {};
            return *ledge > 6.0f && IsNear(GetPlace(hero), { 10.0f, *ledge - TopOfFeet });
        });

        const Words away = { Titles::Moving, "Two pictures of the attack have a shape that hits. The hero swings with their back to the barrel...", "Tag: Attack" };
        const auto swing = [](const Vec2f& facing) {
            const Entity hero = FindPersistent(Str::Hero);
            Place(hero, { 11.5f, 4.9f });
            hero.GetComponent<SpriteAnimatorComponent>().Animator->SetFacing(facing);
            Act(hero, Str::Attack);
        };
        const auto hasEnded = [] { return !IsActing(FindPersistent(Str::Hero)); };
        const auto countsHits = [](int left) { return FindPersistent(Str::Barrel).GetComponent<Hits>().Left == left; };

        Do(away, 0.0f, [swing] { swing({ 0.0f, 1.0f }); });
        Watch(away, 0.2f);
        WaitFor(away, MostSeconds, hasEnded);
        Check(away, ReadSeconds, "A swing the other way hits nothing", [countsHits] { return countsHits(3); });

        const Words at = { Titles::Moving, "...and now facing it. One swing is one hit, although two pictures have the shape.", "Tag: Attack" };
        Do(at, 0.0f, [swing] { swing({ 0.0f, -1.0f }); });
        Watch(at, 0.2f);
        WaitFor(at, MostSeconds, hasEnded);
        Check(at, ReadSeconds, "One swing at it is one hit", [countsHits] { return countsHits(2); });
    }
}
