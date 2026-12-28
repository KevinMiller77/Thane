#include <algorithm>
#include <cmath>
#include <cstdio>

#include <director.h>
#include <show_input.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Together[] = "28. All at once";
    }

    Str( ShowTogether  );
    Str( ShowGreeting  );
    Str( ShowGold      );
    Str( WorkshopTheme );

    Str( Track         );
    Str( Visitor       );
    Str( Smith         );
    Str( Camera        );
    Str( Speech        );
    Str( Gold          );
    Str( Frame         );

    Str( Ball          );
    Str( Coin          );
    Str( Star          );
    Str( Shape         );
    Str( Speed         );
    Str( Coins         );
    Str( Color         );
    Str( Amount        );

    Str( en            );
    Str( de            );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 5.0f;
    static constexpr float RoomSeconds = 20.0f;

    static constexpr size_t BallCount = 200;
    static constexpr int CoinsOnTrack = 40;
    static constexpr int CoinsInside = 60;
    static constexpr int StarColumns = 35;
    static constexpr int StarRows = 20;
    static constexpr int StarCount = StarColumns * StarRows;
    static constexpr size_t ThingCount = BallCount + CoinsOnTrack + CoinsInside + StarCount;

    static constexpr float WalkSpeed = 2.0f;
    static constexpr float StarSeconds = 15.0f;
    static constexpr float TickSeconds = 0.5f;
    static const Vec2f InsideWalls = { 6.9f, 3.75f };

    static int GetGold() {
        return Storage::Get(Lifetime::Playthrough).GetValues().Get(Str::ShowGold, 0);
    }

    static float GetTurn(Entity entity) {
        return entity.GetComponent<TransformComponent>().Rotation.Z;
    }

    static Entity AddShape(Scene& scene, const std::string& name, const Vec2f& place, float size, const Vec4f& color, int layer) {
        Entity shape = scene.CreateEntity(name);
        shape.AddComponent<SpriteRendererComponent>(color).SortLayer = layer;
        shape.GetComponent<TransformComponent>().Scale = { size, size, 1.0f };
        Place(shape, place);

        return shape;
    }

    static void AddBox(Entity entity, const std::string& tag) {
        entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f }), tag, Str::Shape });
    }

    void BounceOff::OnCreate() {
        m_Velocity = GetComponent<MoverComponent2D>().Velocity;
    }

    void BounceOff::OnContactBegin(const Contact2D& contact) {
        const float towards = Vec2f::Dot(m_Velocity, contact.Direction);
        if (towards >= 0.0f)
            return;

        m_Bounces++;
        m_Velocity = m_Velocity - contact.Direction * (2.0f * towards);
        GetComponent<MoverComponent2D>().Velocity = m_Velocity;
    }

    void GiveGold::OnOverlapBegin(const Contact2D& contact) {
        if (contact.Other.GetName() != Str::Visitor)
            return;

        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::ShowGold, GetGold() + 1);
        GetScene()->RemoveEntity(GetEntity());
    }

    void FillRoom::OnCreate() {
        m_GoldAtStart = GetGold();

        const std::vector<Vec2f> coins = AddCoins();
        AddBalls(coins);
        AddStars();

        GetScene()->Every(TickSeconds, [this] { m_Ticks++; });
        GetScene()->MoveAlong(FindByName(Str::Visitor), FindByName(Str::Track).GetComponent<PathComponent>().GetPath(), { .Speed = WalkSpeed, .OnDone = [this] { m_Rounds++; } });
        GetScene()->Follow(FindByName(Str::Smith), FindByName(Str::Visitor), { .Speed = WalkSpeed * 2.0f, .StopsAt = 1.2f });
    }

    std::vector<Vec2f> FillRoom::AddCoins() {
        const Path track = FindByName(Str::Track).GetComponent<PathComponent>().GetPath();
        std::vector<Vec2f> places;
        for (int i = 0; i < CoinsOnTrack; i++) {
            const Vec3f place = track.GetPoint(track.GetLength() * (static_cast<float>(i) + 0.9f) / static_cast<float>(CoinsOnTrack));
            places.push_back({ place.X, place.Y });
        }
        for (int i = 0; i < CoinsInside; i++)
            places.push_back({ -3.6f + 0.65f * static_cast<float>(i % 12), -1.3f + 0.65f * static_cast<float>(i / 12) });

        for (const Vec2f& place : places) {
            Entity coin = AddShape(*GetScene(), Str::Coin, place, 0.2f, { 1.0f, 0.8f, 0.25f, 1.0f }, 1);
            AddBox(coin, CollisionTags::Solid);
            coin.AddComponent<NativeScriptComponent>().Bind<GiveGold>();
        }

        return places;
    }

    // On the free places between the coins
    void FillRoom::AddBalls(const std::vector<Vec2f>& coins) {
        size_t made = 0;
        for (int i = 0; made < BallCount && i < 29 * 16; i++) {
            const Vec2f place = { -6.5f + 0.46f * static_cast<float>(i % 29), -3.45f + 0.46f * static_cast<float>(i / 29) };
            const auto isClose = [&place](const Vec2f& coin) { return IsNear(coin, place, 0.25f); };
            if (std::ranges::any_of(coins, isClose))
                continue;

            Entity ball = AddShape(*GetScene(), Str::Ball, place, 0.18f, { 0.35f, 0.6f, 1.0f, 1.0f }, 2);
            AddBox(ball, CollisionTags::Body);
            const float angle = static_cast<float>(made) * 2.4f, speed = 1.5f + static_cast<float>(made % 5) * 0.5f;
            ball.AddComponent<MoverComponent2D>().Velocity = Vec2f(std::cos(angle), std::sin(angle)) * speed;
            ball.AddComponent<NativeScriptComponent>().Bind<BounceOff>();
            made++;
        }
    }

    void FillRoom::AddStars() {
        for (int i = 0; i < StarCount; i++) {
            const Vec2f place = { -6.6f + 0.388f * static_cast<float>(i % StarColumns), -3.5f + 0.368f * static_cast<float>(i / StarColumns) };
            Entity star = AddShape(*GetScene(), Str::Star, place, 0.12f, { 0.16f, 0.2f, 0.34f, 1.0f }, -2);
            GetScene()->AnimateValue(star, &TransformComponent::Rotation, Vec3f(0.0f, 0.0f, static_cast<float>(1 + i % 7)), { .Seconds = StarSeconds, .OnDone = [this] { m_StarsDone++; } });
        }
    }

    void FillRoom::OnUpdate(float ts) {
        for (const std::string& name : { Str::Visitor, Str::Smith }) {
            const Vec2f place = GetPlace(FindByName(name)), way = place - m_LastPlaces[name];
            const bool isWalking = Vec2f::Magnitude(way) > 0.001f;
            GetAnimator(name).SetFloat(Str::Speed, isWalking ? 1.0f : 0.0f);
            if (isWalking)
                GetAnimator(name).SetFacing(way);
            m_LastPlaces[name] = place;
        }

        SetWords(Str::Gold, TextID("Show.Coins", { { Str::Coins, GetGold() } }));
    }

    // Measures the real time of each picture
    class FrameClock : public Layer {
    public:
        FrameClock() : Layer("FrameClock") {}

        float Seconds = 0.0f;
        float Slowest = 0.0f;
        int Pictures = 0;

        float GetAverage() const { return Pictures > 0 ? Seconds / static_cast<float>(Pictures) : 0.0f; }

        void OnUpdate(float ts) override {
            Seconds += ts;
            Slowest = std::max(Slowest, ts);
            Pictures++;
            if (Pictures % 20 == 0)
                SetWords(Str::Frame, Describe());
        }

        std::string Describe() const {
            char text[96];
            std::snprintf(text, sizeof(text), "%.1f ms a picture, slowest %.1f", GetAverage() * 1000.0f, Slowest * 1000.0f);
            return text;
        }
    };

    struct BusyRoom {
        Ref<FrameClock> Clock;
        Ref<SoundPlayer> Music;
        Ref<Material> Tint;
        std::string Language;

        Talk Running;
        std::vector<std::string> Said;
        Sequence Around;
        std::vector<Listener> Listeners;

        double PlayedAtStart = 0.0;
        double PlayedBefore = 0.0;
        float SecondsBefore = 0.0f;
        float TurnBefore = 0.0f;
        int GoldAtSave = -1;
        bool WereOutlinesShown = false;

        void Begin();
        void End();
    };

    static FillRoom& GetRoom() {
        return *FindByName(Str::Camera).GetScript<FillRoom>();
    }

    static double GetPlayedSeconds() {
        return Scenes::GetCurrent()->GetSecondsPlayed();
    }

    void BusyRoom::Begin() {
        Clock = CreateRef<FrameClock>();
        Application::Get()->PushOverlay(Clock);

        Music = SoundPlayer::Create(AssetManager::Load<Sound>(Str::WorkshopTheme), false, true, IsSilent() ? 0.0001f : 0.4f);
        Music->Play();

        Language = Languages::GetCurrent().Code;
        Languages::Set(Str::en);

        WereOutlinesShown = PathOutlines::IsEnabled();
        PathOutlines::SetEnabled(true);

        Listeners.push_back(Events::Listen<DialogueStarted>([this](const DialogueStarted& started) { Running = started.Talk; }));
        Listeners.push_back(Events::Listen<DialogueSaid>([this](const DialogueSaid& said) {
            Said.push_back(said.Line.Words.Get());
            SetWords(Str::Speech, said.Line.Speaker + ": " + Said.back());
        }));
        Listeners.push_back(Events::Listen<DialogueEnded>([](const DialogueEnded& ended) { SetWords(Str::Speech, ""); }));

        PlayedAtStart = GetPlayedSeconds();
    }

    void BusyRoom::End() {
        Application::Get()->PopOverlay(Clock);
        Music->Stop();
        Languages::Set(Language);
        PathOutlines::SetEnabled(WereOutlinesShown);
        *this = {};
    }

    static std::vector<Entity> FindBalls() {
        std::vector<Entity> balls;
        Scene& scene = *Scenes::GetCurrent();
        for (const entt::entity handle : scene.GetView<MoverComponent2D>()) {
            if (const Entity entity(handle, &scene); entity.GetScript<BounceOff>())
                balls.push_back(entity);
        }

        return balls;
    }

    static bool IsInside(Entity ball) {
        const Vec2f place = GetPlace(ball);
        return std::abs(place.X) < InsideWalls.X && std::abs(place.Y) < InsideWalls.Y;
    }

    void Director::WriteTogether() {
        const Ref<BusyRoom> room = CreateRef<BusyRoom>();
        const Words begin = { Titles::Together, "Everything together for 20 seconds: 200 balls that bounce, 100 coins and 700 stars that turn.", "scenes/Show/ShowTogether.thicket" };
        OpenScene(begin, Str::ShowTogether);
        Do(begin, 0.0f, [room] { room->Begin(); });
        Check(begin, 0.0f, "1000 things are in the room", [] { return CountCalled(Str::Ball) + CountCalled(Str::Coin) + CountCalled(Str::Star) >= ThingCount - 2 && FindBalls().size() == BallCount && CountCalled(Str::Star) == StarCount; });
        Watch(begin, 2.0f);

        WriteBusyRoom(room);
        WriteBusyEnd(room);
        Do(begin, 0.0f, [room] { room->End(); });
    }

    void Director::WriteBusyRoom(const Ref<BusyRoom>& room) {
        const Words talk = { Titles::Together, "The two talk while they walk. He collects the coins on the yellow and blue line, which is his path.", "PathOutlines::SetEnabled( true );" };
        Do(talk, 0.0f, [room] {
            room->Around = Scenes::GetCurrent()->StartSequence();
            room->Around.Talk(Str::ShowGreeting);
        });
        Watch(talk, 1.5f);
        Do(talk, 0.0f, [room] { room->Running.NextLine(); });
        Watch(talk, 1.5f);
        Do(talk, 0.0f, [room] { room->Running.NextLine(); });
        Watch(talk, 0.3f);
        Check(talk, 0.0f, "Both lines are said, then it ends", [room] { return room->Said.size() == 2 && !room->Around.IsRunning(); });

        const Words menu = { Titles::Together, "A menu over all of it. Down and Enter choose German, and nothing behind it waits.", "Languages::Set( \"de\" );" };
        Do(menu, 0.0f, [room] { room->PlayedBefore = GetPlayedSeconds(); });
        ShowMenu(menu, [](Screen& screen) {
            Column& page = screen.Add<Column>();
            page.Place = Place::Center;
            page.Padding = Vec2f(30.0f, 24.0f);
            page.Gap = 10.0f;
            page.Back.Color = { 0.03f, 0.04f, 0.07f, 0.95f };
            for (const auto& [words, code] : { std::pair("English", Str::en), std::pair("Deutsch", Str::de) }) {
                Button& button = page.Add<Button>(words);
                button.Width = 240.0f;
                button.OnClick = [code] { Languages::Set(code); };
            }
        });
        Tap(menu, KeyCode::Down, 1);
        Tap(menu, KeyCode::Enter, 1);
        Watch(menu, 0.3f);
        Check(menu, 0.0f, "The coins are counted in German", [] { return Languages::GetCurrent().Code == Str::de && GetWords(Str::Gold).ends_with("Münzen"); });
        Check(menu, 0.0f, "The room went on behind the menu", [room] { return GetPlayedSeconds() - room->PlayedBefore > 0.5; });
        Do(menu, 0.0f, [] { CloseShownMenus(); });

        const Words slow = { Titles::Together, "Two seconds in slow motion, and blue. Everything has to be slower by the same.", "scene.ChangeSpeed( 0.5f );   scene.AddPostEffect( tint );" };
        const Ref<TimeHandle> half = CreateRef<TimeHandle>();
        Do(slow, 0.0f, [room, half] {
            room->Tint = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Tint)));
            room->Tint->Set(Str::Color, Vec4f(0.55f, 0.75f, 1.0f, 1.0f));
            room->Tint->Set(Str::Amount, 1.0f);
            Scenes::GetCurrent()->AddPostEffect(room->Tint);
            *half = Scenes::GetCurrent()->ChangeSpeed(0.5f);
        });
        Watch(slow, 0.1f);
        Do(slow, 0.0f, [room] {
            room->PlayedBefore = GetPlayedSeconds();
            room->SecondsBefore = room->Clock->Seconds;
            room->TurnBefore = GetTurn(FindByName(Str::Star));
        });
        Watch(slow, 1.9f);
        Check(slow, 0.0f, "The room is half as fast, the stars too", [room] {
            const float real = room->Clock->Seconds - room->SecondsBefore, played = static_cast<float>(GetPlayedSeconds() - room->PlayedBefore);
            const float turned = GetTurn(FindByName(Str::Star)) - room->TurnBefore;
            return real > 1.5f && IsNear(played / real, 0.5f, 0.03f) && turned > 0.0f && IsNear(turned * StarSeconds, played, 0.1f);
        });
        Do(slow, 0.0f, [room, half] {
            half->Stop();
            Scenes::GetCurrent()->RemovePostEffect(room->Tint);
        });

        const Words save = { Titles::Together, "The game is saved in the middle of it, and the camera shakes.", "Saves::Write( \"Demo\" );   camera.Shake.Start( 0.3f, 0.5f );" };
        Do(save, 0.0f, [this, room] {
            room->GoldAtSave = GetGold();
            FindByName(Str::Camera).GetComponent<CameraComponent>().Shake.Start(0.3f, 0.5f);
            AskToSave(Str::Demo);
        });
        WaitFor(save, MostSeconds, [this] { return m_Saves.contains(Str::Demo); });
        Check(save, 0.0f, "It is saved while all goes on", [this, room] { return m_Saves[Str::Demo] && room->GoldAtSave > 0 && room->GoldAtSave < CoinsOnTrack; });
    }

    void Director::WriteBusyEnd(const Ref<BusyRoom>& room) {
        const Words rest = { Titles::Together, "Now it only runs, until 20 seconds are over.", "scene.Every( 0.5f, tick );" };
        WaitFor(rest, RoomSeconds, [room] { return room->Clock->Seconds >= RoomSeconds; });
        Do(rest, 0.0f, [room] { room->SecondsBefore = room->Clock->Seconds; });

        const Words after = { Titles::Together, "20 seconds are over. What has to be true now?", "" };
        Check(after, 0.0f, "All 200 balls are between the walls", [] {
            const std::vector<Entity> balls = FindBalls();
            return balls.size() == BallCount && std::ranges::all_of(balls, IsInside);
        });
        Check(after, 0.0f, "Each ball has bounced", [] {
            int bounces = 0;
            const std::vector<Entity> balls = FindBalls();
            for (Entity ball : balls)
                bounces += ball.GetScript<BounceOff>()->GetBounces();
            LOG_INF("[Demo] The balls bounced %d times\n", bounces);

            return std::ranges::all_of(balls, [](Entity ball) { return ball.GetScript<BounceOff>()->GetBounces() > 0; });
        });
        Check(after, 0.0f, "He has his 40 coins, the others lie", [] { return GetRoom().GetRounds() == 1 && GetGold() == CoinsOnTrack && CountCalled(Str::Coin) == CoinsInside; });
        Check(after, 0.0f, "His friend stands behind him", [] { return IsNear(Vec2f::Magnitude(GetPlace(FindByName(Str::Visitor)) - GetPlace(FindByName(Str::Smith))), 1.2f, 0.05f); });
        Check(after, 0.0f, "All 700 stars are done, each once", [] { return GetRoom().GetStarsDone() == StarCount; });
        Check(after, 0.0f, "The timer missed no half second", [] {
            const int wanted = static_cast<int>(GetPlayedSeconds() / TickSeconds);
            return wanted > 30 && std::abs(GetRoom().GetTicks() - wanted) <= 1;
        });
        Check(after, ReadSeconds, "The music played all the time", [room] { return room->Music->IsPlaying() && room->Music->GetPlayedSeconds() > 1.0f; });

        const Words frame = { Titles::Together, "And how long did each picture take? 33 milliseconds would be 30 pictures a second.", "" };
        Check(frame, ReadSeconds, "More than 30 pictures a second", [room] {
            LOG_INF("[Demo] %d things: %s, %d pictures in %.1f s\n", static_cast<int>(ThingCount), room->Clock->Describe().c_str(), room->Clock->Pictures, room->Clock->Seconds);
            return room->Clock->GetAverage() < 1.0f / 30.0f;
        });

        const Words load = { Titles::Together, "The save from the middle is loaded, and the coins are as many as they were then.", "Saves::Load( \"Demo\" );" };
        Load(load, Str::Demo);
        WaitForFade(load);
        Check(load, ReadSeconds, "As many coins as when it was saved", [room] { return Scenes::GetEntry().Reason == EntryReason::Load && GetRoom().GetGoldAtStart() == room->GoldAtSave; });
    }
}
