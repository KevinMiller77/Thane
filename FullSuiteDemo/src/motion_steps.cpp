#include <director.h>
#include <show_things.h>

#include <algorithm>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Motion[] = "20. Motion";
    }

    Str( ShowMotion );

    Str( Even      );
    Str( Gathering );
    Str( Bouncing  );
    Str( Jumping   );

    Str( Track     );
    Str( Rider     );
    Str( Follower  );
    Str( Walker    );
    Str( Wall      );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 5.0f;

    static constexpr float LeftEnd = -6.0f;
    static constexpr float WayLength = 8.0f;

    static float GetPart(const std::string& name) {
        return (GetPlace(FindByName(name)).X - LeftEnd) / WayLength;
    }

    static Vec3f GetWayEnd(const std::string& name, float part) {
        return { LeftEnd + WayLength * part, GetPlace(FindByName(name)).Y, 0.0f };
    }

    struct Race {
        TimeHandle Even;
        int Done = 0;
        bool JumpsInQuarters = true;
    };

    struct Ride {
        std::vector<int> Points;
        int Done = 0;
        int Blocked = 0;
        TimeHandle Following;
    };

    struct Played {
        Sequence Running;
        int Begun = 0;
        int Ended = 0;
        float StoppedAt = 0.0f;
    };

    // Goes right, waits and goes back
    static void Play(const Ref<Played>& played, int times) {
        *played = {};
        for (const char* name : { Str::Even, Str::Gathering })
            Place(FindByName(name), { LeftEnd, GetPlace(FindByName(name)).Y });

        const Entity even = FindByName(Str::Even), gathering = FindByName(Str::Gathering);
        played->Running = Scenes::GetCurrent()->StartSequence();
        played->Running
            .Do([played] { played->Begun++; })
            .AnimateValue(even, &TransformComponent::Translation, GetWayEnd(Str::Even, 1.0f), { .Seconds = 0.6f })
            .Wait(0.2f)
            .AnimateValue(gathering, &TransformComponent::Translation, GetWayEnd(Str::Gathering, 1.0f), { .Seconds = 0.6f })
            .Together([even, gathering](Sequence& all) {
                all.AnimateValue(even, &TransformComponent::Translation, GetWayEnd(Str::Even, 0.0f), { .Seconds = 0.3f });
                all.AnimateValue(gathering, &TransformComponent::Translation, GetWayEnd(Str::Gathering, 0.0f), { .Seconds = 0.3f });
            })
            .Do([played] { played->Ended++; })
            .Repeat(times);
    }

    void Director::WriteMotion() {
        OpenScene({ Titles::Motion, "Things that move by themselves: the game says where to and how long.", "scenes/Show/ShowMotion.thicket" }, Str::ShowMotion);
        WriteEases();
        WriteWays();
        WriteSequences();
    }

    void Director::WriteEases() {
        const Ref<Race> race = CreateRef<Race>();
        const Words eases = { Titles::Motion, "Four boxes need two seconds. Red goes evenly, green gathers speed, blue bounces, yellow goes in four jumps.", "scene.AnimateValue( box, &TransformComponent::Translation, end, { .Seconds = 2.0f, .Ease = Ease::InQuad } );" };
        Do(eases, 0.0f, [race] {
            const auto start = [race](const std::string& name, const Ease& ease) {
                return Scenes::GetCurrent()->AnimateValue(FindByName(name), &TransformComponent::Translation, GetWayEnd(name, 1.0f), { .Seconds = 2.0f, .Ease = ease, .OnDone = [race] { race->Done++; } });
            };
            race->Even = start(Str::Even, Ease::Linear);
            start(Str::Gathering, Ease::InQuad);
            start(Str::Bouncing, Ease::OutBounce);
            start(Str::Jumping, Ease::Steps(4));
        });
        WaitFor(eases, 1.0f, [race] {
            const float quarters = GetPart(Str::Jumping) * 4.0f;
            race->JumpsInQuarters &= IsNear(quarters, std::round(quarters), 0.01f);
            return false;
        });
        Check(eases, 0.0f, "Red is as far as the time", [race] { return race->Even.IsRunning() && IsNear(GetPart(Str::Even), race->Even.GetProgress(), 0.01f) && GetPart(Str::Even) > 0.4f; });
        Check(eases, 0.0f, "Green is as far as its square", [race] {
            const float part = race->Even.GetProgress();
            return IsNear(GetPart(Str::Gathering), part * part, 0.01f) && part < 0.9f;
        });
        Check(eases, 0.0f, "Yellow stands only at the marks", [race] { return race->JumpsInQuarters && IsNear(GetPart(Str::Jumping) * 4.0f, 2.0f, 1.0f) && GetPart(Str::Jumping) > 0.0f; });
        WaitFor(eases, MostSeconds, [race] { return race->Done == 4; });
        Watch(eases, 0.2f);
        Check(eases, ReadSeconds, "All four arrive, each once", [race] {
            return race->Done == 4 && std::ranges::all_of(std::vector<std::string> { Str::Even, Str::Gathering, Str::Bouncing, Str::Jumping }, [](const std::string& name) { return IsNear(GetPart(name), 1.0f, 0.001f); });
        });
    }

    void Director::WriteWays() {
        static const Vec2f TrackEnd = { 1.0f, -3.4f };
        static const Vec2f BehindWall = { 6.5f, -2.0f };

        const Ref<Ride> ride = CreateRef<Ride>();
        const Words along = { Titles::Motion, "Red goes along a path of the scene. The green one follows and keeps a distance of 1.", "scene.MoveAlong( rider, track.GetComponent<PathComponent>().GetPath(), { .Speed = 4.0f } );" };
        Do(along, 0.0f, [ride] {
            Scene& scene = *Scenes::GetCurrent();
            const Entity rider = FindByName(Str::Rider);
            scene.MoveAlong(rider, FindByName(Str::Track).GetComponent<PathComponent>().GetPath(), { .Speed = 4.0f, .OnPoint = [ride](int point) { ride->Points.push_back(point); }, .OnDone = [ride] { ride->Done++; } });
            ride->Following = scene.Follow(FindByName(Str::Follower), rider, { .Speed = 6.0f, .StopsAt = 1.0f });
        });
        Watch(along, 1.5f);
        Check(along, 0.0f, "After 1.5 seconds it is 6 along", [ride] {
            const Path path = FindByName(Str::Track).GetComponent<PathComponent>().GetPath();
            return ride->Done == 0 && IsNear(path.GetClosestDistance(FindByName(Str::Rider).GetComponent<TransformComponent>().Translation), 6.0f, 0.3f);
        });
        WaitFor(along, MostSeconds, [ride] { return ride->Done > 0; });
        Watch(along, 1.0f);
        Check(along, ReadSeconds, "It passes each corner and arrives", [ride] {
            std::string points;
            for (const int point : ride->Points)
                points += " " + std::to_string(point);
            LOG_INF("[Demo] Points passed:%s\n", points.c_str());

            return ride->Points == std::vector<int> { 1, 2, 3 } && ride->Done == 1 && IsNear(GetPlace(FindByName(Str::Rider)), TrackEnd, 0.001f);
        });
        Check(along, ReadSeconds, "The other one stops 1 behind", [ride] {
            const float distance = Vec2f::Magnitude(GetPlace(FindByName(Str::Rider)) - GetPlace(FindByName(Str::Follower)));
            ride->Following.Stop();
            return IsNear(distance, 1.0f, 0.05f);
        });

        const Words wall = { Titles::Motion, "Blue wants to go to the other side of the wall. It gets no further, and the game is told.", "{ .Speed = 4.0f, .OnBlocked = lookForAnotherWay }" };
        Do(wall, 0.0f, [ride] {
            *ride = {};
            Scenes::GetCurrent()->MoveTo(FindByName(Str::Walker), { BehindWall.X, BehindWall.Y, 0.0f }, { .Speed = 4.0f, .OnDone = [ride] { ride->Done++; }, .OnBlocked = [ride] { ride->Blocked++; }, .BlockedAfter = 0.5f });
        });
        Watch(wall, 2.0f);
        Check(wall, ReadSeconds, "It is told once, and stands at the wall", [ride] { return ride->Blocked == 1 && ride->Done == 0 && IsNear(GetPlace(FindByName(Str::Walker)), { 4.35f - 0.4f, -2.0f }); });

        const Words open = { Titles::Motion, "The wall goes, and blue goes on by itself.", "scene.RemoveEntity( wall );" };
        Do(open, 0.0f, [] { Scenes::GetCurrent()->RemoveEntity(FindByName(Str::Wall)); });
        WaitFor(open, MostSeconds, [ride] { return ride->Done > 0; });
        Check(open, ReadSeconds, "Then it arrives", [ride] { return ride->Done == 1 && IsNear(GetPlace(FindByName(Str::Walker)), BehindWall); });
    }

    void Director::WriteSequences() {
        const Ref<Played> played = CreateRef<Played>();
        const Words repeat = { Titles::Motion, "Steps one after the other: red, a short wait, green, both back. All of it twice.", "scene.StartSequence().AnimateValue( ... ).Wait( 0.2f ).Together( ... ).Repeat( 2 );" };
        Do(repeat, 0.0f, [played] { Play(played, 2); });
        WaitFor(repeat, 0.9f, [played] { return played->Running.GetStep() == 3 && GetPart(Str::Gathering) > 0.0f; });
        Check(repeat, 0.0f, "Green waits until red is there", [] { return IsNear(GetPart(Str::Even), 1.0f, 0.001f) && GetPart(Str::Gathering) < 0.9f; });
        WaitFor(repeat, MostSeconds, [played] { return !played->Running.IsRunning(); });
        Check(repeat, ReadSeconds, "It is played twice, then it ends", [played] { return played->Begun == 2 && played->Ended == 2 && !played->Running.IsRunning(); });

        const Words stop = { Titles::Motion, "The same, but the game stops it on the way. All stay where they are.", "sequence.Stop();" };
        Do(stop, 0.0f, [played] { Play(played, 1); });
        Watch(stop, 0.3f);
        Do(stop, 0.0f, [played] {
            played->Running.Stop();
            played->StoppedAt = GetPart(Str::Even);
        });
        Watch(stop, 1.0f);
        Check(stop, ReadSeconds, "Stopped: nothing more happens", [played] {
            return played->StoppedAt > 0.1f && played->StoppedAt < 0.9f && GetPart(Str::Even) == played->StoppedAt && played->Begun == 1 && played->Ended == 0;
        });

        const Words skip = { Titles::Motion, "And now it is skipped at its start. All has to be as if it had been watched.", "sequence.Finish();" };
        Do(skip, 0.0f, [played] { Play(played, 1); });
        Watch(skip, 0.3f);
        Do(skip, 0.0f, [played] { played->Running.Finish(); });
        Check(skip, ReadSeconds, "Skipped: every step is done at once", [played] {
            return played->Begun == 1 && played->Ended == 1 && !played->Running.IsRunning() && IsNear(GetPart(Str::Even), 0.0f, 0.001f) && IsNear(GetPart(Str::Gathering), 0.0f, 0.001f);
        });
    }
}
