#include <Utils/FileIO.h>
#include <director.h>
#include <show_input.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Rooms[] = "26. Rooms";
    }

    Str( ShowRedRoom  );
    Str( ShowBlueRoom );
    Str( BrokenRoom   );

    Str( Guest        );
    Str( Wheel        );
    Str( Crate        );

    Str( Crates       );
    Str( Knock        );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 5.0f;
    static constexpr float SwitchSeconds = 0.6f;

    static float GetTurn() {
        return FindByName(Str::Wheel).GetComponent<TransformComponent>().Rotation.Z;
    }

    void PrepareRoom::OnCreate() {
        if (const Entity door = Scenes::GetEntryPoint()) {
            const Vec2f place = GetPlace(door);
            Place(FindByName(Str::Guest), { place.X + (place.X < 0.0f ? 1.2f : -1.2f), place.Y });
        }

        const int crates = Scenes::GetEntry().Values.Get(Str::Crates, 0);
        for (int i = 0; i < crates; i++) {
            Entity crate = Scenes::GetCurrent()->CreateEntity(Str::Crate);
            crate.AddComponent<SpriteRendererComponent>(Vec4f(0.75f, 0.55f, 0.3f, 1.0f));
            Place(crate, { -4.5f + 1.5f * static_cast<float>(i), -2.8f });
        }
    }

    void PrepareRoom::OnUpdate(float ts) {
        FindByName(Str::Wheel).GetComponent<TransformComponent>().Rotation.Z += 2.0f * ts;
    }

    // Two halves that meet in the middle. It writes down what it was asked to draw
    class Curtain : public SceneTransition {
    public:
        Curtain() { OutSeconds = InSeconds = SwitchSeconds; }

        void Draw(float covered, const Vec2f& screenSize) override {
            static const Vec4f Cloth = { 0.55f, 0.08f, 0.15f, 1.0f };

            const float width = screenSize.X * 0.5f * covered;
            for (const float middle : { width * 0.5f, screenSize.X - width * 0.5f })
                Renderer2D::DrawQuad(Vec3f(middle, screenSize.Y * 0.5f, 0.0f), Vec3f(width, screenSize.Y, 1.0f), Vec3f(), Cloth);

            const std::string& room = Scenes::GetCurrentName();
            if (m_Room.empty())
                First = covered;
            else if (m_Room != room) {
                AtSwap = Last;
                CratesInFirstPicture = CountCalled(Str::Crate);
            }
            m_Room = room;
            Last = covered;
        }

        float First = 0.0f;
        float AtSwap = 0.0f;
        float Last = 0.0f;
        size_t CratesInFirstPicture = 0;

    private:
        std::string m_Room;
    };

    struct HeardRooms {
        std::vector<std::string> Order;
        std::string Failed;
        int Knocks = 0;

        std::string From;
        float TurnBefore = 0.0f;
        float Turned = 0.0f;
        float Took = 0.0f;
        int Frames = 0;

        Ref<Curtain> Cloth;
        Ref<Curtain> SecondCloth;
        bool WasRefused = false;
        bool WasTaken = false;

        Ref<ActionSet> Set;
        std::vector<Listener> Listeners;

        void Listen();
        void Leave(const std::string& room, const SwitchOptions& options);
        void Follow(float seconds);
    };

    void HeardRooms::Listen() {
        Set = CreateRef<ActionSet>();
        Set->Add({ Str::Knock, { KeyCode::F } });
        Actions::Push(Set);

        Listeners.push_back(Actions::Listen({ Str::Knock }, ActionMoment::Triggered, [this](const ActionEvent& action) { Knocks++; }));
        Listeners.push_back(Events::Listen<SceneLeaving>([this](const SceneLeaving& leaving) { Order.push_back("leaves " + leaving.Scene.GetName()); }));
        Listeners.push_back(Events::Listen<SceneEntered>([this](const SceneEntered& entered) { Order.push_back("enters " + entered.Scene.GetName()); }));
        Listeners.push_back(Events::Listen<SceneSwitchFailed>([this](const SceneSwitchFailed& failed) { Failed = failed.Name; }));
    }

    void HeardRooms::Leave(const std::string& room, const SwitchOptions& options) {
        Order.clear();
        Failed.clear();
        Knocks = Frames = 0;
        Turned = Took = 0.0f;
        From = Scenes::GetCurrentName();
        TurnBefore = GetTurn();

        Scenes::Switch(room, options);
    }

    // As long as the old room is there
    void HeardRooms::Follow(float seconds) {
        Frames++;
        if (Scenes::GetCurrentName() != From)
            return;

        Turned = GetTurn() - TurnBefore;
        Took = seconds;
    }

    void Director::FollowSwitch(const Words& words, const std::string& room, const Ref<HeardRooms>& rooms) {
        WaitFor(words, MostSeconds, [this, room, rooms] {
            rooms->Follow(m_StepTime);
            return Scenes::GetCurrentName() == room && !Scenes::IsSwitching();
        });
    }

    static Ref<FadeTransition> MakeFade(const Vec4f& color) {
        const Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        fade->OutSeconds = fade->InSeconds = SwitchSeconds;
        fade->Color = color;

        return fade;
    }

    void Director::WriteRooms() {
        const Ref<HeardRooms> rooms = CreateRef<HeardRooms>();
        const Words begin = { Titles::Rooms, "Two rooms, and the ways from one to the other. The wheel turns as long as its room goes on.", "scenes/Show/ShowRedRoom.thicket" };
        OpenScene(begin, Str::ShowRedRoom);
        WaitForFade(begin);
        Do(begin, 0.0f, [rooms] { rooms->Listen(); });

        WriteTransitions(rooms);
        WriteArrivals(rooms);
        WriteFailedSwitches(rooms);
        WriteStatesOverRooms();

        Do(begin, 0.0f, [rooms] {
            Actions::Pop(rooms->Set);
            *rooms = {};
        });
    }

    void Director::WriteTransitions(const Ref<HeardRooms>& rooms) {
        const auto knock = [this](const Words& words) {
            Do(words, 0.0f, [] { SendKey(KeyCode::F, true); });
            Watch(words, 0.1f);
            Do(words, 0.0f, [] { SendKey(KeyCode::F, false); });
        };

        const Words atOnce = { Titles::Rooms, "Without a transition the next room is there in the next picture.", "Scenes::Switch( \"ShowBlueRoom\" );" };
        Do(atOnce, 0.0f, [rooms] {
            Scenes::SetTransition(nullptr);
            rooms->Leave(Str::ShowBlueRoom, {});
        });
        FollowSwitch(atOnce, Str::ShowBlueRoom, rooms);
        Do(atOnce, 0.0f, [] { UseFade(); });
        Check(atOnce, ReadSeconds, "At once is one frame", [rooms] { return rooms->Frames == 1; });

        const Words fade = { Titles::Rooms, "A white fade of 0.6 seconds. The old room goes on until it is covered.", "fade->OutSeconds = 0.6f;" };
        Do(fade, 0.0f, [rooms] { rooms->Leave(Str::ShowRedRoom, { .Transition = MakeFade(Vec4f(1.0f)) }); });
        FollowSwitch(fade, Str::ShowRedRoom, rooms);
        Check(fade, 0.0f, "Covering takes its 0.6 seconds", [rooms] { return IsNear(rooms->Took, SwitchSeconds, 0.1f); });
        Check(fade, ReadSeconds, "The old room goes on meanwhile", [rooms] { return rooms->Turned > 0.8f; });

        const Words blocked = { Titles::Rooms, "Somebody presses F while it is covered. That doesn't count, so nobody starts a game twice.", "fade->BlocksActions = true;" };
        Do(blocked, 0.0f, [rooms] { rooms->Leave(Str::ShowBlueRoom, { .Transition = MakeFade({ 0.0f, 0.0f, 0.0f, 1.0f }) }); });
        knock(blocked);
        FollowSwitch(blocked, Str::ShowBlueRoom, rooms);
        Check(blocked, ReadSeconds, "A key during the switch is not heard", [rooms] { return rooms->Knocks == 0; });

        const Words still = { Titles::Rooms, "Now F counts, and both rooms stand still until the switch is over.", "fade->OldSceneRuns = fade->NewSceneRuns = false;" };
        Do(still, 0.0f, [rooms] {
            const Ref<FadeTransition> black = MakeFade({ 0.0f, 0.0f, 0.0f, 1.0f });
            black->BlocksActions = black->OldSceneRuns = black->NewSceneRuns = false;
            rooms->Leave(Str::ShowRedRoom, { .Transition = black });
        });
        knock(still);
        FollowSwitch(still, Str::ShowRedRoom, rooms);
        Watch(still, 0.3f);
        const Ref<float> whileUncovered = CreateRef<float>(-1.0f);
        Do(still, 0.0f, [whileUncovered] { *whileUncovered = GetTurn(); });
        Watch(still, 0.8f);
        Check(still, 0.0f, "Without the block it is heard", [rooms] { return rooms->Knocks == 1; });
        Check(still, ReadSeconds, "Both rooms wait for the end", [rooms, whileUncovered] { return rooms->Turned < 0.1f && *whileUncovered == 0.0f && GetTurn() > 0.3f; });
    }

    void Director::WriteArrivals(const Ref<HeardRooms>& rooms) {
        const Words curtain = { Titles::Rooms, "The game's own transition, a curtain. It is asked how much is covered, and draws it.", "void Draw( float covered, const Vec2f& screenSize ) override;" };
        Do(curtain, 0.0f, [rooms] {
            rooms->Cloth = CreateRef<Curtain>();
            rooms->Leave(Str::ShowBlueRoom, { .EntryPoint = Str::West, .Values = { { Str::Crates, 7 } }, .Transition = rooms->Cloth });
        });
        Watch(curtain, 0.2f);
        Do(curtain, 0.0f, [rooms] { rooms->WasRefused = !Scenes::Switch(Str::ShowRedRoom); });
        FollowSwitch(curtain, Str::ShowBlueRoom, rooms);
        WaitForFade(curtain);
        Watch(curtain, 0.3f);
        Check(curtain, 0.0f, "Swapped only when all is covered", [rooms] { return rooms->Cloth->AtSwap == 1.0f && rooms->Cloth->Last < 0.1f; });
        Check(curtain, ReadSeconds, "Another switch meanwhile is refused", [rooms] { return rooms->WasRefused && Scenes::GetCurrentName() == Str::ShowBlueRoom; });

        const Words arrival = { Titles::Rooms, "The room was told to have 7 crates, and that the guest comes from the west. It did that unseen.", ".EntryPoint = \"West\", .Values = { { \"Crates\", 7 } }" };
        Check(arrival, 0.0f, "Ready before its first picture", [rooms] { return rooms->Cloth->CratesInFirstPicture == 7; });
        Check(arrival, 0.0f, "The guest stands at the west door", [] { return IsNear(GetPlace(FindByName(Str::Guest)), Vec2f(-4.8f, -0.2f)); });
        Check(arrival, 0.0f, "It knows where the guest comes from", [] {
            const SceneEntry& entry = Scenes::GetEntry();
            return entry.Reason == EntryReason::Switch && entry.From == Str::ShowRedRoom && entry.EntryPoint == Str::West;
        });
        Check(arrival, ReadSeconds, "One leaves, then the other is entered", [rooms] { return rooms->Order == std::vector<std::string> { "leaves ShowRedRoom", "enters ShowBlueRoom" }; });

        const Words again = { Titles::Rooms, "The same room is built again. It has the same guest and the same 7 crates.", "Scenes::Reload();" };
        Do(again, 0.0f, [] {
            Scenes::GetCurrent()->RemoveEntity(FindByName(Str::Crate));
            Scenes::Reload();
        });
        FollowSwitch(again, Str::ShowBlueRoom, rooms);
        WaitForFade(again);
        Check(again, ReadSeconds, "Again with the same 7 crates", [] {
            return Scenes::GetEntry().Reason == EntryReason::Reload && CountCalled(Str::Crate) == 7 && Scenes::GetEntry().EntryPoint == Str::West;
        });

        const Words turn = { Titles::Rooms, "The curtain opens, and is halfway when the guest turns around. It closes from where it is.", "Scenes::Switch( \"ShowBlueRoom\" );" };
        Do(turn, 0.0f, [rooms] {
            rooms->Cloth = CreateRef<Curtain>();
            rooms->Leave(Str::ShowRedRoom, { .Transition = rooms->Cloth });
        });
        FollowSwitch(turn, Str::ShowRedRoom, rooms);
        Watch(turn, 0.3f);
        Do(turn, 0.0f, [rooms] {
            rooms->SecondCloth = CreateRef<Curtain>();
            rooms->WasTaken = Scenes::Switch(Str::ShowBlueRoom, { .Transition = rooms->SecondCloth });
        });
        FollowSwitch(turn, Str::ShowBlueRoom, rooms);
        WaitForFade(turn);
        Watch(turn, 0.3f);
        Check(turn, 0.0f, "Taken while the room is uncovered", [rooms] { return rooms->WasTaken && Scenes::GetCurrentName() == Str::ShowBlueRoom; });
        Check(turn, 0.0f, "The curtain doesn't jump", [rooms] { return rooms->Cloth->Last > 0.2f && rooms->Cloth->Last < 0.8f && IsNear(rooms->SecondCloth->First, rooms->Cloth->Last, 0.1f); });
        Check(turn, ReadSeconds, "Without a name it is the usual door", [] { return IsNear(GetPlace(FindByName(Str::Guest)), Vec2f(4.8f, -0.2f)); });
    }

    // Half a file, as after a full disk
    static bool MakeBrokenRoom() {
        const Ref<SceneAsset> room = CreateRef<SceneAsset>();
        room->CopyFrom(*Scenes::GetCurrent());
        room->SetCodeName(Str::BrokenRoom);
        const std::string file = std::string(Str::BrokenRoom) + room->GetExtension();

        std::string text;
        if (!AssetManager::Save(room, GetMadePath(file)) || !LoadFile(GetMadeFile(file), text))
            return false;

        return SaveFile(GetMadeFile(file), text.substr(0, text.size() / 2) + "\n  [");
    }

    void Director::WriteBrokenRoom(const Ref<HeardRooms>& rooms) {
        const Words broken = { Titles::Rooms, "The file of the next room is broken. The game is told so, and nobody has left the blue room.", "void OnEvent( const SceneSwitchFailed& failed ) override;" };
        const Ref<bool> isMade = CreateRef<bool>(false);
        Do(broken, 0.0f, [rooms, isMade] {
            *isMade = MakeBrokenRoom();
            rooms->Leave(Str::BrokenRoom, {});
        });
        WaitFor(broken, MostSeconds, [rooms] { return !rooms->Failed.empty(); });
        Do(broken, 0.0f, [] { RemoveMadeFiles(); });
        Check(broken, 0.0f, "A broken room is told by its name", [rooms, isMade] { return *isMade && rooms->Failed == Str::BrokenRoom; });
        Check(broken, ReadSeconds, "Everyone is still in the old one", [rooms] { return Scenes::GetCurrentName() == Str::ShowBlueRoom && rooms->Order.empty() && !Scenes::IsSwitching(); });
    }

    void Director::WriteFailedSwitches(const Ref<HeardRooms>& rooms) {
        if (MakesFiles())
            WriteBrokenRoom(rooms);

        const Words unknown = { Titles::Rooms, "A name with a mistake in it is refused at once. The log says which one is the closest.", "Scenes::Switch( \"ShowBlueRom\" )" };
        Check(unknown, ReadSeconds, "An unknown name is refused", [] { return !Scenes::Switch("ShowBlueRom") && !Scenes::IsSwitching(); });
    }

    // A window over the room that counts what it is asked for
    class Board : public AppState {
    public:
        Board(const std::string& name, const Vec2f& offset) : AppState(name), m_Offset(offset) {
            Blocks = ActionBlocks::Nothing;
        }

        int Updates = 0;
        int Draws = 0;

        void OnAttach() override {
            Column& back = AddScreen(GetName()).Add<Column>();
            back.Place = Place::Center;
            back.Offset = m_Offset;
            back.Padding = Vec2f(50.0f, 40.0f);
            back.Back.Color = { 0.12f, 0.14f, 0.2f, 1.0f };

            Label& words = back.Add<Label>(GetName());
            words.Size = 44.0f;
        }

        void OnUpdate(float ts) override { Updates++; }
        void OnDraw(const Vec2f& screenSize) override { Draws++; }

    private:
        Vec2f m_Offset;
    };

    // Pauses everything below it for a second, and measures whether that is true
    class Question : public Board {
    public:
        Question(const Ref<Board>& below) : Board("Question", { 120.0f, 60.0f }), m_Below(below) {
            PausesBelow = true;
        }

        float Open = 0.0f;
        int BelowUpdates = 0;
        float RoomTurned = 0.0f;

        void OnUpdate(float ts) override {
            if (Open == 0.0f) {
                m_UpdatesBefore = m_Below->Updates;
                m_TurnBefore = GetTurn();
            }

            Open += ts;
            BelowUpdates = m_Below->Updates - m_UpdatesBefore;
            RoomTurned = GetTurn() - m_TurnBefore;
            if (Open >= 1.0f)
                Close();
        }

    private:
        Ref<Board> m_Below;
        int m_UpdatesBefore = 0;
        float m_TurnBefore = 0.0f;
    };

    struct ShownBoards {
        Ref<Board> Map;
        Ref<Thane::AppState> Top;
        Ref<Demo::Question> Question;
        float TurnBefore = 0.0f;
        int UpdatesBefore = 0;
        int DrawsBefore = 0;

        void Remember() {
            TurnBefore = GetTurn();
            UpdatesBefore = Map->Updates;
            DrawsBefore = Map->Draws;
        }
    };

    static std::vector<std::string> ListStates() {
        std::vector<std::string> names;
        for (const Ref<AppState>& state : AppStates::GetFromBottom())
            names.push_back(state->GetName());

        return names;
    }

    void Director::WriteStatesOverRooms() {
        const Ref<ShownBoards> boards = CreateRef<ShownBoards>();
        const Words map = { Titles::Rooms, "A map over the room. It stops nothing, so the wheel goes on.", "AppStates::Push( CreateRef<Board>( \"Map\" ) );" };
        Do(map, 0.0f, [boards] {
            boards->Map = CreateRef<Board>("Map", Vec2f(-120.0f, -40.0f));
            AppStates::Push(boards->Map);
            boards->Remember();
        });
        Watch(map, 0.6f);
        Check(map, ReadSeconds, "Room and map both go on", [boards] { return GetTurn() - boards->TurnBefore > 0.8f && boards->Map->Updates > 10; });

        const Words question = { Titles::Rooms, "A question over the map. All below it waits for a second, then it closes itself.", "state.PausesBelow = true;" };
        Do(question, 0.0f, [boards] {
            boards->Question = CreateRef<Question>(boards->Map);
            AppStates::Push(boards->Question);
        });
        WaitFor(question, MostSeconds, [boards] { return boards->Question->Open >= 1.0f; });
        Watch(question, 0.3f);
        Check(question, 0.0f, "Below the question all waits", [boards] { return boards->Question->Open >= 1.0f && boards->Question->BelowUpdates == 0 && boards->Question->RoomTurned == 0.0f; });
        Check(question, ReadSeconds, "It closes itself, the map stays", [] { return ListStates() == std::vector<std::string> { "Map" }; });

        const Words swap = { Titles::Rooms, "A hint over the map, then the map is swapped for a book. The book is below the hint too.", "AppStates::Swap( map, book );" };
        Do(swap, 1.0f, [boards] { AppStates::Push(CreateRef<Board>("Hint", Vec2f(120.0f, 60.0f))); });
        Do(swap, 0.0f, [boards] {
            const Ref<Board> book = CreateRef<Board>("Book", Vec2f(-120.0f, -40.0f));
            AppStates::Swap(boards->Map, book);
            boards->Map = book;
        });
        Watch(swap, 0.2f);
        Check(swap, ReadSeconds, "A swap keeps the place in the order", [] { return ListStates() == std::vector<std::string> { "Book", "Hint" }; });

        const Words hides = { Titles::Rooms, "", "state.HidesBelow = true;" };
        Do(hides, 0.0f, [boards] {
            boards->Top = CreateRef<Board>("All else is hidden, but goes on", Vec2f());
            boards->Top->HidesBelow = true;
            AppStates::Push(boards->Top);
        });
        Watch(hides, 0.2f);
        Do(hides, 0.0f, [boards] { boards->Remember(); });
        Watch(hides, 0.8f);
        Check(hides, ReadSeconds, "Hidden is not drawn, but goes on", [boards] {
            return boards->Map->Draws == boards->DrawsBefore && boards->Map->Updates > boards->UpdatesBefore + 10 && GetTurn() - boards->TurnBefore > 1.0f;
        });

        const Words none = { Titles::Rooms, "All of them are closed at once, and the room is seen again.", "AppStates::Use( {} );" };
        Do(none, 0.0f, [] { AppStates::Use({}); });
        Watch(none, 0.2f);
        Check(none, ReadSeconds, "None is left", [] { return AppStates::GetFromBottom().empty(); });
        Do(none, 0.0f, [boards] { *boards = {}; });
    }
}
