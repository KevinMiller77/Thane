#include <algorithm>
#include <utility>

#include <director.h>
#include <show_input.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Made[] = "27. Made in code";
    }

    Str( ShowWorkbench );

    Str( MadeTiles     );
    Str( MadeMachine   );
    Str( MadeMap       );
    Str( MadeKeys      );
    Str( MadeTalk      );
    Str( MadeGems      );
    Str( MadeRoom      );

    Str( Figure        );
    Str( Map           );
    Str( Camera        );
    Str( Speech        );
    Str( Files         );

    Str( Idle          );
    Str( Jump          );
    Str( Wave          );
    Str( Start         );
    Str( Ground        );
    Str( Stone         );
    Str( Ruby          );
    Str( Opal          );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 5.0f;

    static constexpr uint32_t TilePixels = 16;
    static constexpr uint32_t TileCount = 4;
    static constexpr uint32_t MapWidth = 12;
    static constexpr uint32_t MapHeight = 4;
    static constexpr int RubyPrice = 40;

    enum Tile : int32_t { GrassTile, StoneTile, StandingTile, JumpingTile };

    static constexpr char Line[] = "Nobody wrote me into a file. The show did.";

    struct Gem {
        int Price = 0;
        bool IsRare = false;

        Fields( Price, IsRare );
    };

    struct MadeThings {
        std::weak_ptr<Asset> Original;
        std::vector<uint8_t> Picture;
        bool IsSaved = false;
        bool WereLabelsHidden = false;

        std::string Said;
        int Waves = 0;
        Ref<ActionSet> Keys;

        std::vector<Listener> Listeners;
    };

    static bool IsInFigure(int x, int y, bool isJumping) {
        const int top = isJumping ? 1 : 4;
        const bool isBody = x >= 4 && x < 12 && y >= top && y < top + 8;
        const bool isLeg = (x == 5 || x == 10) && y >= top + 8 && y < (isJumping ? top + 10 : 16);
        const bool isEye = (x == 6 || x == 9) && y == top + 2;

        return (isBody && !isEye) || isLeg;
    }

    static Vec4<uint8_t> GetPixel(int32_t tile, int x, int y) {
        const bool isEdge = x == 0 || y == 0 || x == 15 || y == 15;
        if (tile == GrassTile)
            return (x * 7 + y * 5) % 11 == 0 ? Vec4<uint8_t>(120, 215, 110, 255) : Vec4<uint8_t>(70, 160, 80, 255);
        if (tile == StoneTile)
            return isEdge ? Vec4<uint8_t>(80, 80, 95, 255) : Vec4<uint8_t>(140, 140, 155, 255);

        return IsInFigure(x, y, tile == JumpingTile) ? Vec4<uint8_t>(255, 205, 80, 255) : Vec4<uint8_t>(0, 0, 0, 0);
    }

    // A TGA file: 18 bytes that describe it, then blue, green, red and alpha of each pixel from the top left
    static std::vector<uint8_t> PaintPicture() {
        static constexpr uint8_t PlainColors = 2, BitsPerPixel = 32, FromTopWithAlpha = 0x28;

        std::vector<uint8_t> file(18, 0);
        file[2] = PlainColors;
        file[12] = TilePixels * TileCount;
        file[14] = TilePixels;
        file[16] = BitsPerPixel;
        file[17] = FromTopWithAlpha;

        for (uint32_t y = 0; y < TilePixels; y++) {
            for (uint32_t x = 0; x < TilePixels * TileCount; x++) {
                const Vec4<uint8_t> color = GetPixel(static_cast<int32_t>(x / TilePixels), static_cast<int>(x % TilePixels), static_cast<int>(y));
                file.insert(file.end(), { color.Z, color.Y, color.X, color.W });
            }
        }

        return file;
    }

    static std::string GetThebble(const std::string& name) {
        return GetMadePath(name + AssetExtensions::Thebble);
    }

    static std::vector<std::string> ListMadeFiles() {
        std::vector<std::string> names;
        std::error_code error;
        for (const std::filesystem::directory_entry& file : std::filesystem::directory_iterator(GetMadeFile(""), error))
            names.push_back(file.path().stem().string());
        std::sort(names.begin(), names.end());

        return names;
    }

    static void ShowFiles() {
        SetWords(Str::Files, std::to_string(ListMadeFiles().size()) + " files made so far");
    }

    static void WriteDown(MadeThings& made, const Ref<Asset>& asset, const std::string& name) {
        made.IsSaved = AssetManager::Save(asset, GetMadePath(name + asset->GetExtension()));
        made.Original = asset;
        ShowFiles();
    }

    // The original is gone, so what Load gives comes from the file
    static bool IsOnlyInFile(const MadeThings& made, const std::string& name) {
        return made.IsSaved && made.Original.expired() && std::ranges::count(ListMadeFiles(), name) == 1;
    }

    // The engine keeps talks and tables, to read them again when their files change. So their file is read beside it
    static bool IsSameInFile(const MadeThings& made, const std::string& name) {
        const Ref<Asset> original = made.Original.lock(), read = AssetFile::Load(GetMadeFile(name + AssetExtensions::Thebble));
        if (!made.IsSaved || !original || !read || read == original)
            return false;

        const std::optional<AssetContent> wanted = AssetFile::GetContent(*original), found = AssetFile::GetContent(*read);
        return wanted && found && wanted->Text == found->Text;
    }

    static void MakeTiles(MadeThings& made) {
        made.Picture = PaintPicture();
        const Ref<TextureAsset> picture = CreateRef<TextureAsset>();
        picture->SetFile(made.Picture);

        const Ref<TileSet> tiles = CreateRef<TileSet>(picture, TilePixels, TilePixels);
        tiles->AddTag(StoneTile, Str::Stone);
        WriteDown(made, tiles, Str::MadeTiles);
    }

    static Ref<Flipbook> MakeBook(const std::vector<Tile>& frames) {
        const Ref<TileSet> tiles = AssetManager::Load<TileSet>(Str::MadeTiles);
        const Ref<Flipbook> book = CreateRef<Flipbook>();
        book->SetPixelsPerUnit(8.0f);
        for (const Tile tile : frames)
            book->AddFrame(tiles, tile, 2);

        return book;
    }

    static void MakeFigure(MadeThings& made) {
        const Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence(Str::Idle)->SetFlipbook(MakeBook({ StandingTile }));
        const Ref<AnimSequence> jump = moves->AddSequence(Str::Jump);
        jump->SetFlipbook(MakeBook({ JumpingTile, StandingTile, JumpingTile }));
        jump->SetLooping(false);

        const Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
        machine->AddState(Str::Idle, Str::Idle);
        machine->AddState(Str::Jump, Str::Jump);
        machine->AddTransition(Str::Idle, Str::Jump).OnTrigger(Str::Jump);
        machine->AddTransition(Str::Jump, Str::Idle).AfterSequenceEnds();
        WriteDown(made, machine, Str::MadeMachine);
    }

    static int32_t GetWantedTile(uint32_t x, uint32_t y) {
        return y == MapHeight - 1 || (x + y) % 5 == 0 ? StoneTile : GrassTile;
    }

    static void MakeMap(MadeThings& made) {
        const Ref<TileMap> map = CreateRef<TileMap>(AssetManager::Load<TileSet>(Str::MadeTiles), MapWidth, MapHeight, 0.5f);
        map->AddLayer(Str::Ground);
        for (uint32_t y = 0; y < MapHeight; y++) {
            for (uint32_t x = 0; x < MapWidth; x++)
                map->SetTile(0, x, y, GetWantedTile(x, y));
        }
        WriteDown(made, map, Str::MadeMap);
    }

    static bool IsMapAsPainted(const TileMap& map) {
        for (uint32_t y = 0; y < MapHeight; y++) {
            for (uint32_t x = 0; x < MapWidth; x++) {
                if (map.GetTile(0, x, y) != GetWantedTile(x, y))
                    return false;
            }
        }

        return map.GetWidth() == MapWidth && map.GetHeight() == MapHeight;
    }

    static void AddFigure(Scene& scene, const Vec2f& place) {
        Entity figure = scene.CreateEntity(Str::Figure);
        figure.AddComponent<SpriteRendererComponent>();
        figure.AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(Str::MadeMachine));
        Place(figure, place);
    }

    static void AddMap(Scene& scene, const Vec2f& corner) {
        Entity map = scene.CreateEntity(Str::Map);
        map.AddComponent<TileMapComponent>(AssetManager::Load<TileMap>(Str::MadeMap));
        Place(map, corner);
    }

    // A scene that was never on, only made and written down
    static void MakeRoom(MadeThings& made) {
        const Ref<Scene> scene = CreateRef<SceneAsset>()->CreateScene();
        AddMap(*scene, { -3.0f, -0.5f });
        AddFigure(*scene, { 0.5f, 0.5f });

        Entity camera = scene->CreateEntity(Str::Camera);
        SceneCamera& view = camera.AddComponent<CameraComponent>().Camera;
        view.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        view.SetOrthographic(11.25f, -1.0f, 1.0f);
        Place(camera, { 2.8f, -1.3f });

        const Ref<SceneAsset> room = CreateRef<SceneAsset>();
        room->CopyFrom(*scene);
        WriteDown(made, room, Str::MadeRoom);
    }

    void Director::WriteMade() {
        const Words begin = { Titles::Made, "Nothing of what comes now lies in the project. The show makes it, saves it, forgets it and reads it again.", "scenes/Show/ShowWorkbench.thicket" };
        OpenScene(begin, Str::ShowWorkbench);
        if (!MakesFiles()) {
            Say({ Titles::Made, "A finished game only reads its files, so there is nothing to see here. It is made while a game is developed.", "" }, ReadSeconds);
            return;
        }

        const Ref<MadeThings> made = CreateRef<MadeThings>();
        Do(begin, 0.0f, [this, made] {
            RemoveMadeFiles();
            made->WereLabelsHidden = std::exchange(m_AreLabelsHidden, true);
        });
        WaitForFade(begin);

        WriteMadePictures(made);
        WriteMadeWords(made);
        WriteMadeRoom(made);

        Do(begin, 0.0f, [this, made] {
            m_AreLabelsHidden = made->WereLabelsHidden;
            Actions::Pop(made->Keys);
            *made = {};
            RemoveMadeFiles();
        });
    }

    void Director::WriteMadePictures(const Ref<MadeThings>& made) {
        const Words tiles = { Titles::Made, "Four small pictures, painted pixel by pixel, and cut into tiles. One Save writes both files.", "AssetManager::Save( tiles, \"ShowMade/MadeTiles.thebble\" );" };
        Do(tiles, 0.0f, [made] { MakeTiles(*made); });
        Check(tiles, 0.0f, "The tiles bring their picture along", [made] { return made->IsSaved && ListMadeFiles() == std::vector<std::string> { "MadeTiles", "MadeTilesTexture" }; });
        Check(tiles, 0.0f, "Read again, they are the same", [made] {
            const bool isForgotten = IsOnlyInFile(*made, Str::MadeTiles);
            const Ref<TileSet> read = AssetManager::Load<TileSet>(Str::MadeTiles);
            return isForgotten && read->GetTileCount() == TileCount && read->HasTag(StoneTile, Str::Stone) && !read->HasTag(GrassTile, Str::Stone);
        });
        Check(tiles, 0.0f, "Each pixel of the picture is too", [made] { return AssetManager::Load<TextureAsset>("MadeTilesTexture")->GetFile() == made->Picture; });
        Do(tiles, ReadSeconds, [] {
            const Ref<TileSet> read = AssetManager::Load<TileSet>(Str::MadeTiles);
            for (uint32_t i = 0; i < TileCount; i++) {
                Entity shown = Scenes::GetCurrent()->CreateEntity("Tile");
                shown.AddComponent<SpriteRendererComponent>(read->GetTile(i), Vec4f(1.0f));
                shown.GetComponent<TransformComponent>().Scale = { 0.7f, 0.7f, 1.0f };
                Place(shown, { -6.35f + 0.77f * static_cast<float>(i), 2.2f });
            }
        });

        const Words figure = { Titles::Made, "Two moves out of these tiles. The machine is saved, and with it all it needs.", "machine->AddTransition( \"Idle\", \"Jump\" ).OnTrigger( \"Jump\" );" };
        const Ref<size_t> filesBefore = CreateRef<size_t>(0);
        Do(figure, 0.0f, [made, filesBefore] {
            *filesBefore = ListMadeFiles().size();
            MakeFigure(*made);
        });
        Check(figure, 0.0f, "One Save, six files", [made, filesBefore] { return IsOnlyInFile(*made, Str::MadeMachine) && ListMadeFiles().size() == *filesBefore + 6; });
        Do(figure, 1.0f, [] { AddFigure(*Scenes::GetCurrent(), { -1.4f, 2.2f }); });

        const Words keys = { Titles::Made, "The key J is made too. It is pressed, and the figure that was read from its file jumps.", "keys->Add( { \"Wave\", { KeyCode::J } } );" };
        Do(keys, 0.0f, [made] {
            const Ref<ActionSet> set = CreateRef<ActionSet>();
            set->Add({ Str::Wave, { KeyCode::J } });
            WriteDown(*made, set, Str::MadeKeys);
        });
        const Ref<bool> isForgotten = CreateRef<bool>(false);
        Do(keys, 0.0f, [made, isForgotten] {
            *isForgotten = IsOnlyInFile(*made, Str::MadeKeys);
            made->Keys = AssetManager::Load<ActionSet>(Str::MadeKeys);
            Actions::Push(made->Keys);
            made->Listeners.push_back(Actions::Listen({ Str::Wave }, ActionMoment::Triggered, [made = made.get()](const ActionEvent& action) {
                made->Waves++;
                GetAnimator(Str::Figure).SetTrigger(Str::Jump);
            }));
        });
        Check(keys, 0.0f, "Before the key it stands", [] { return GetAnimator(Str::Figure).GetStateName() == Str::Idle; });
        Tap(keys, KeyCode::J, 1);
        Check(keys, 0.0f, "The key is heard, and it jumps", [made, isForgotten] { return *isForgotten && made->Waves == 1 && GetAnimator(Str::Figure).GetStateName() == Str::Jump; });
        WaitFor(keys, MostSeconds, [] { return GetAnimator(Str::Figure).GetStateName() == Str::Idle; });
        Check(keys, ReadSeconds, "After the jump it stands again", [] { return GetAnimator(Str::Figure).GetStateName() == Str::Idle; });

        const Words map = { Titles::Made, "A map of 48 tiles. After it was read again each one has to be what was painted.", "map->SetTile( layer, x, y, tile );" };
        Do(map, 0.0f, [made] { MakeMap(*made); });
        Check(map, ReadSeconds, "All 48 tiles are as painted", [made] {
            const bool isOnlyInFile = IsOnlyInFile(*made, Str::MadeMap);
            AddMap(*Scenes::GetCurrent(), { 0.7f, 3.2f });
            return isOnlyInFile && IsMapAsPainted(*AssetManager::Load<TileMap>(Str::MadeMap));
        });
    }

    void Director::WriteMadeWords(const Ref<MadeThings>& made) {
        const Words talk = { Titles::Made, "A talk is made, saved and started. What it says is what the code told it.", "talk->AddPart( \"Start\" ).Say( \"Nobody wrote me ...\" );" };
        Do(talk, 0.0f, [made] {
            const Ref<Dialogue> dialogue = CreateRef<Dialogue>();
            dialogue->AddPart(Str::Start).Say(Line);
            WriteDown(*made, dialogue, Str::MadeTalk);
        });
        Do(talk, 0.0f, [made] {
            made->Listeners.push_back(Events::Listen<DialogueSaid>([made = made.get()](const DialogueSaid& said) {
                made->Said = said.Line.Words.Get();
                SetWords(Str::Speech, made->Said);
            }));
            Scenes::GetCurrent()->StartDialogue(Str::MadeTalk);
        });
        WaitFor(talk, MostSeconds, [made] { return !made->Said.empty(); });
        Check(talk, ReadSeconds, "It says what the code wrote", [made] { return IsSameInFile(*made, Str::MadeTalk) && made->Said == Line; });

        const Words gems = { Titles::Made, "A table of two gems. The game has read its tables long ago, and knows this one once its window is in front again.", "gems->Set( \"Ruby\", Gem { .Price = 40 } );" };
        Do(gems, 0.0f, [made] {
            const Ref<DataTable> table = CreateRef<DataTable>();
            table->Set(Str::Ruby, Gem { .Price = RubyPrice, .IsRare = true });
            table->Set(Str::Opal, Gem { .Price = 15 });
            WriteDown(*made, table, Str::MadeGems);
        });
        Do(gems, 0.0f, [] { ComeBackToWindow(); });
        Check(gems, ReadSeconds, "The table knows both gems", [made] {
            return IsSameInFile(*made, Str::MadeGems) && Tables::GetAll<Gem>().size() == 2 && Tables::Get<Gem>(Str::Ruby).Price == RubyPrice && Tables::Get<Gem>(Str::Ruby).IsRare && Tables::Get<Gem>(Str::Opal).Price == 15;
        });
    }

    void Director::WriteMadeRoom(const Ref<MadeThings>& made) {
        const Words again = { Titles::Made, "The same map is saved once more. Nothing is different, so the file isn't touched.", "AssetManager::Save( map, \"ShowMade/MadeMap.thebble\" );" };
        const Ref<std::filesystem::file_time_type> writtenAt = CreateRef<std::filesystem::file_time_type>();
        Do(again, 0.0f, [made, writtenAt] {
            *writtenAt = std::filesystem::last_write_time(GetMadeFile("MadeMap.thebble"));
            const Ref<TileMap> map = AssetManager::Load<TileMap>(Str::MadeMap);
            made->IsSaved = AssetManager::Save(map, GetThebble(Str::MadeMap));
        });
        Check(again, 0.0f, "Without a change nothing is written", [made, writtenAt] { return made->IsSaved && std::filesystem::last_write_time(GetMadeFile("MadeMap.thebble")) == *writtenAt; });
        Check(again, ReadSeconds, "A file of another kind is safe", [] { return !AssetManager::Save(CreateRef<ActionSet>(), GetThebble(Str::MadeMap)) && IsMapAsPainted(*AssetFile::Load<TileMap>(GetMadeFile("MadeMap.thebble"))); });

        const Words room = { Titles::Made, "Last a whole room, with the map and the figure. The game goes there as to any other.", "room->CopyFrom( *scene );   Scenes::Switch( \"MadeRoom\" );" };
        Do(room, 0.0f, [made] { MakeRoom(*made); });
        Check(room, 0.0f, "The room is only in its file", [made] { return IsOnlyInFile(*made, Str::MadeRoom); });
        Do(room, 0.0f, [] { Scenes::Switch(Str::MadeRoom); });
        WaitFor(room, MostSeconds, [] { return Scenes::GetCurrentName() == Str::MadeRoom && !Scenes::IsSwitching(); });
        WaitForFade(room);
        Check(room, 0.0f, "Map and figure are where they were put", [] {
            const Entity map = FindByName(Str::Map), figure = FindByName(Str::Figure);
            return map && figure && GetPlace(map) == Vec2f(-3.0f, -0.5f) && GetPlace(figure) == Vec2f(0.5f, 0.5f) && IsMapAsPainted(*map.GetComponent<TileMapComponent>().Map.Get());
        });
        Tap(room, KeyCode::J, 1);
        Check(room, ReadSeconds, "The figure jumps there too", [made] { return made->Waves == 2 && GetAnimator(Str::Figure).GetStateName() == Str::Jump; });
    }
}
