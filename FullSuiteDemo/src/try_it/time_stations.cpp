#include <try_it/stations.h>

#include <array>

#include <try_it/controls.h>
#include <try_it/opened_menu.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    Str( Camera       );
    Str( Collider     );

    Str( SpeedsRoom   );
    Str( SequenceRoom );
    Str( MovingRoom   );
    Str( FirstRoom    );
    Str( SecondRoom   );

    Str( Red          );
    Str( Green        );
    Str( Blue         );

    Str( Walker       );
    Str( Follower     );
    Str( Rider        );
    Str( Wall         );

    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static constexpr float ViewHeight = 11.25f;

    static const Vec4f RoomColor = { 0.05f, 0.07f, 0.11f, 1.0f };
    static const Vec4f OtherRoomColor = { 0.12f, 0.06f, 0.1f, 1.0f };
    static const Vec4f RedColor = { 0.9f, 0.3f, 0.25f, 1.0f };
    static const Vec4f GreenColor = { 0.35f, 0.8f, 0.4f, 1.0f };
    static const Vec4f BlueColor = { 0.35f, 0.55f, 0.95f, 1.0f };
    static const Vec4f GrayColor = { 0.5f, 0.5f, 0.55f, 1.0f };

    static const Path& GetRound() {
        static const Path s_Round({ { -6.0f, 0.0f, 0.0f }, { 0.0f, 2.5f, 0.0f }, { 6.0f, 0.0f, 0.0f }, { 0.0f, -2.0f, 0.0f } }, { .IsCurved = true, .IsClosed = true });
        return s_Round;
    }

    static void AddCamera(Scene& scene, const Vec4f& background) {
        SceneCamera& view = scene.CreateEntity(Str::Camera).AddComponent<CameraComponent>().Camera;
        view.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        view.SetOrthographic(ViewHeight, -1.0f, 1.0f);
        scene.SetClearColor(background);
    }

    static Entity AddBox(Scene& scene, const std::string& name, const Vec3f& place, const Vec4f& color, const Vec3f& size = { 0.8f, 0.8f, 1.0f }) {
        Entity box = scene.CreateEntity(name);
        box.AddComponent<SpriteRendererComponent>(color);
        box.GetComponent<TransformComponent>().Translation = place;
        box.GetComponent<TransformComponent>().Scale = size;

        return box;
    }

    static bool IsIn(const std::string& scene) {
        return Scenes::GetCurrent() && Scenes::GetCurrentName() == scene;
    }

    static Column& AddLowColumn(Panel& area) {
        Column& column = area.Add<Column>();
        column.Place = Place::Bottom;
        column.Gap = UsualGap;

        return column;
    }

    static void BuildSpeedsRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        scene.MoveAlong(AddBox(scene, Str::Red, {}, RedColor), GetRound(), { .Seconds = 4.0f, .Times = Forever });

        Entity ignores = AddBox(scene, Str::Blue, {}, BlueColor);
        ignores.AddComponent<SpeedComponent>().IgnoresSceneSpeed = true;
        scene.MoveAlong(ignores, GetRound(), { .Seconds = 4.0f, .Times = Forever, .StartsAt = 6.0f });

        const Ref<int> rings = CreateRef<int>(0);
        scene.Every(1.0f, [rings] { ++*rings; });

        Label& words = AddWords(scene.AddScreen(), [rings] { return Text("The scene has counted " + std::to_string(*rings) + " seconds"); }, 32.0f, WordColor);
        words.Place = Place::Center;
        scene.AnimateValue(words, &Widget::Offset, Vec2f(0.0f, 60.0f), { .Seconds = 1.0f, .Ease = Ease::InOutSine, .Times = Forever, .GoesBack = true });
    }

    static void BuildSpeeds(StationPage& page, Panel& area) {
        static constexpr std::array<float, 5> Speeds = { 1.0f, 0.1f, 0.0f, 2.0f, 4.0f };

        Scenes::Switch(Str::SpeedsRoom);
        const Ref<TimeHandle> change = CreateRef<TimeHandle>();
        Column& column = AddLowColumn(area);
        AddWords(column, [] { return Text("Speed now: " + DescribeNumber(Scenes::GetCurrent() ? Scenes::GetCurrent()->GetSpeed() : 0.0f)); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        for (const float speed : Speeds) {
            AddButton(row, "Speed " + DescribeNumber(speed), [change, speed] {
                change->Stop();
                if (IsIn(Str::SpeedsRoom))
                    *change = Scenes::GetCurrent()->ChangeSpeed(speed, { .EaseIn = 0.3f });
            });
        }

        Row& others = AddControlRow(column);
        AddButton(others, "Freeze for half a second", [] {
            if (IsIn(Str::SpeedsRoom))
                Scenes::GetCurrent()->ChangeSpeed(0.0f, { .Seconds = 0.5f });
        });
        AddButton(others, "Pause under a menu", [] {
            OpenedMenu::Open("Pause", [](OpenedMenu& pause, Column& menu) {
                AddButton(menu, "Go on", [&pause] { pause.Close(); });
                pause.CloseOnBack();
            });
        });
    }

    static void BuildSequenceRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddBox(scene, Str::Red, { -6.0f, 2.0f, 0.0f }, RedColor);
        AddBox(scene, Str::Green, { -6.0f, 0.5f, 0.0f }, GreenColor);
        AddBox(scene, Str::Blue, { -6.0f, -1.0f, 0.0f }, BlueColor);
    }

    struct PlayedSequence {
        Sequence Running;
        int Begun = 0;
        int Ended = 0;
    };

    static void PlaySequence(const Ref<PlayedSequence>& played) {
        if (!IsIn(Str::SequenceRoom))
            return;

        Scene& scene = *Scenes::GetCurrent();
        const Entity red = scene.FindEntity(Str::Red), green = scene.FindEntity(Str::Green), blue = scene.FindEntity(Str::Blue);
        played->Running.Stop();
        played->Begun = played->Ended = 0;
        played->Running = scene.StartSequence();
        played->Running
            .Do([played] { TryIt::Saw("Round " + std::to_string(++played->Begun) + " begins"); })
            .MoveTo(red, { 6.0f, 2.0f, 0.0f }, { .Speed = 10.0f, .Ease = Ease::InOutSine })
            .Wait(0.5f)
            .Together([green, blue](Sequence& all) {
                all.AnimateValue(green, &TransformComponent::Translation, Vec3f(6.0f, 0.5f, 0.0f), { .Seconds = 1.0f, .Ease = Ease::OutBounce });
                all.AnimateValue(blue, &TransformComponent::Translation, Vec3f(6.0f, -1.0f, 0.0f), { .Seconds = 2.0f, .Ease = Ease::OutCubic });
            })
            .Do([] { TryIt::Saw("All are at the right"); })
            .Together([red, green, blue](Sequence& all) {
                all.MoveTo(red, { -6.0f, 2.0f, 0.0f }, { .Seconds = 0.6f });
                all.MoveTo(green, { -6.0f, 0.5f, 0.0f }, { .Seconds = 0.8f });
                all.MoveTo(blue, { -6.0f, -1.0f, 0.0f }, { .Seconds = 1.0f });
            })
            .Do([played] { TryIt::Saw("Round " + std::to_string(++played->Ended) + " ends"); })
            .Repeat(3);
    }

    static void BuildSequence(StationPage& page, Panel& area) {
        Scenes::Switch(Str::SequenceRoom);
        const Ref<PlayedSequence> played = CreateRef<PlayedSequence>();
        Column& column = AddLowColumn(area);
        AddWords(column, [played] {
            const std::string step = played->Running.IsRunning() ? "step " + std::to_string(played->Running.GetStep()) : "not running";
            return Text("Rounds begun " + std::to_string(played->Begun) + ", ended " + std::to_string(played->Ended) + ", " + step);
        }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddButton(row, "Start", [played] { PlaySequence(played); });
        AddButton(row, "Stop", [played] { played->Running.Stop(); });
        AddButton(row, "Finish", [played] { played->Running.Finish(); });
    }

    static Entity AddMover(Scene& scene, const std::string& name, const Vec3f& place, const Vec4f& color) {
        Entity mover = AddBox(scene, name, place, color);
        mover.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.4f), CollisionTags::Body });
        mover.AddComponent<MoverComponent2D>();

        return mover;
    }

    static void BuildMovingRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddBox(scene, Str::Rider, {}, GreenColor, { 0.5f, 0.5f, 1.0f });
        AddMover(scene, Str::Walker, { -6.0f, 1.0f, 0.0f }, RedColor);
        AddMover(scene, Str::Follower, { -8.0f, -1.0f, 0.0f }, BlueColor);

        Entity wall = AddBox(scene, Str::Wall, { 0.0f, 1.0f, 0.0f }, GrayColor, { 0.6f, 3.0f, 1.0f });
        wall.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.3f, -1.5f }, { 0.6f, 3.0f }), CollisionTags::Solid, Str::Collider });
    }

    struct Moves {
        TimeHandle Walk;
        TimeHandle Ride;
        TimeHandle Follow;
        float Speed = 4.0f;
    };

    static void StartFollowing(const Ref<Moves>& moves) {
        if (!IsIn(Str::MovingRoom))
            return;

        Scene& scene = *Scenes::GetCurrent();
        moves->Ride.Stop();
        moves->Follow.Stop();
        moves->Ride = scene.MoveAlong(scene.FindEntity(Str::Rider), GetRound(), { .Speed = moves->Speed, .Times = Forever, .TurnsAlong = true, .StartsAt = Path::Nearest });
        moves->Follow = scene.Follow(scene.FindEntity(Str::Follower), scene.FindEntity(Str::Walker), { .Speed = moves->Speed * 0.7f, .StopsAt = 1.2f, .OnBlocked = [] { TryIt::Saw("The follower is blocked"); } });
    }

    static void WalkTo(const Ref<Moves>& moves, const Vec3f& place) {
        if (!IsIn(Str::MovingRoom))
            return;

        Scene& scene = *Scenes::GetCurrent();
        moves->Walk.Stop();
        moves->Walk = scene.MoveTo(scene.FindEntity(Str::Walker), place, { .Speed = moves->Speed, .OnDone = [] { TryIt::Saw("The walker is there"); }, .OnBlocked = [] { TryIt::Saw("The walker is blocked"); } });
    }

    static void ToggleWall() {
        if (!IsIn(Str::MovingRoom))
            return;

        Entity wall = Scenes::GetCurrent()->FindEntity(Str::Wall);
        bool& isHidden = wall.GetComponent<SpriteRendererComponent>().Hidden;
        isHidden = !isHidden;
        wall.GetComponent<ColliderComponent2D>().SetEnabled(Str::Collider, !isHidden);
    }

    static void BuildMoving(StationPage& page, Panel& area) {
        Scenes::Switch(Str::MovingRoom);
        const Ref<Moves> moves = CreateRef<Moves>();
        Column& column = AddLowColumn(area);

        Slider& speed = AddSlider(column, "Speed of all, from the next start");
        speed.Min = 0.5f;
        speed.Max = 20.0f;
        speed.Value = moves->Speed;
        speed.OnChange = [moves](float value) { moves->Speed = value; };

        Row& row = AddControlRow(column);
        AddButton(row, "Follow and ride", [moves] { StartFollowing(moves); });
        AddButton(row, "Walk to the left", [moves] { WalkTo(moves, { -6.0f, 1.0f, 0.0f }); });
        AddButton(row, "Walk to the right", [moves] { WalkTo(moves, { 6.0f, 1.0f, 0.0f }); });
        AddButton(row, "The wall", ToggleWall);
        AddButton(row, "Stop all", [moves] {
            moves->Walk.Stop();
            moves->Ride.Stop();
            moves->Follow.Stop();
        });
    }

    static int s_RingsInScene = 0;

    static void BuildBusyRoom(Scene& scene, const Vec4f& background, const Vec4f& color) {
        AddCamera(scene, background);
        scene.MoveAlong(AddBox(scene, Str::Rider, {}, color), GetRound(), { .Speed = 6.0f, .Times = Forever });

        const Entity box = AddBox(scene, Str::Red, { -6.0f, 3.0f, 0.0f }, RedColor);
        scene.StartSequence().MoveTo(box, { 6.0f, 3.0f, 0.0f }, { .Seconds = 1.0f }).Wait(0.2f).MoveTo(box, { -6.0f, 3.0f, 0.0f }, { .Seconds = 1.0f }).Repeat(Forever);

        s_RingsInScene = 0;
        scene.Every(0.5f, [] { s_RingsInScene++; });
        scene.ChangeSpeed(0.5f, { .Seconds = 1.0f, .EaseOut = 0.5f });
    }

    static void SwitchBusyRoom() {
        const Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        Scenes::Switch(IsIn(Str::FirstRoom) ? Str::SecondRoom : Str::FirstRoom, { .Transition = fade });
    }

    static void BuildSwitchMeanwhile(StationPage& page, Panel& area) {
        Scenes::Switch(Str::FirstRoom);
        Column& column = AddLowColumn(area);
        AddWords(column, [] { return Text(Scenes::GetCurrentName() + ", half seconds: " + std::to_string(s_RingsInScene)); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddButton(row, "Switch with a fade", SwitchBusyRoom);
        AddButton(row, "Switch at once", [] { Scenes::Switch(IsIn(Str::FirstRoom) ? Str::SecondRoom : Str::FirstRoom); });
        AddButton(row, "Begin this one again", [] { Scenes::Reload(); });
    }

    std::vector<SceneFunction> ListTryScenes() {
        return {
            { Str::SpeedsRoom, BuildSpeedsRoom },
            { Str::SequenceRoom, BuildSequenceRoom },
            { Str::MovingRoom, BuildMovingRoom },
            { Str::FirstRoom, [](Scene& scene) { BuildBusyRoom(scene, RoomColor, GreenColor); } },
            { Str::SecondRoom, [](Scene& scene) { BuildBusyRoom(scene, OtherRoomColor, BlueColor); } }
        };
    }

    StationPart MakeTimeStations() {
        return { "6. Time and moving", {
            { "Speeds", "Slow motion, pause and other speeds",
              "Change the speed again and again, freeze in the middle of a change, and pause.",
              "Red, the words and the seconds follow the speed. Blue doesn't, but a pause stops it too. After a freeze the speed is as before.",
              KeysAndMouse, BuildSpeeds, StationBelow::Scene },
            { "Sequence", "A scene of a sequence",
              "Start it and watch three rounds. Then stop, finish and start it at any moment, also quickly one after the other.",
              "Red goes first, then green and blue together. Each round begins and ends once. After Finish all are at the left, with three ended.",
              KeysAndMouse, BuildSequence, StationBelow::Scene },
            { "Moving", "Moving to, along and after something",
              "Let blue follow red and green ride. Walk to both sides, with the wall and without it, and at other speeds. Take the wall away while red pushes.",
              "Nobody shakes or goes through the wall. Blocked is said once. Red stops exactly at its place.",
              KeysAndMouse, BuildMoving, StationBelow::Scene },
            { "SwitchMeanwhile", "Scenes switched in the middle of it",
              "Switch at any moment, many times, also while it still fades.",
              "Each scene begins at 0 and counts two in a second, after a slow first second. It never counts faster than that.",
              KeysAndMouse, BuildSwitchMeanwhile, StationBelow::Scene }
        } };
    }
}
