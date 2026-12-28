#include <try_it/stations.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>

#include <Utils/FileIO.h>
#include <carrying.h>
#include <hitting.h>
#include <opening.h>
#include <places.h>
#include <save_files.h>
#include <sounds.h>
#include <try_it/controls.h>
#include <try_it/figure.h>
#include <try_it/scene_parts.h>
#include <try_it/station_page.h>
#include <try_it/talk_box.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>
#include <walking.h>

using namespace Thane;

namespace Demo {
    Str( LanguageRoom   );
    Str( FirstRoom      );
    Str( SecondRoom     );

    Str( TryInLanguages );
    Str( TryLines       );

    Str( Coins          );
    Str( Number         );
    Str( TryScore       );
    Str( Speed          );

    static const std::vector<TryDevice> KeysStickMouse = { TryDevice::Keys, TryDevice::Stick, TryDevice::Mouse };
    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static Column& AddDarkColumn(Panel& area) {
        Column& column = AddLowColumn(area);
        column.Back.Color = { 0.0f, 0.0f, 0.0f, 0.75f };

        return column;
    }

    static void BuildLanguageRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        Entity words = scene.CreateEntity("Words");
        words.GetComponent<TransformComponent>().Translation = { 0.0f, 2.2f, 0.0f };
        words.AddComponent<TextComponent>(TextID("Try.InWorld"), 0.8f).Align = TextAlign::Center;
    }

    static void BuildLanguages(StationPage& page, Panel& area) {
        Scenes::Switch(Str::LanguageRoom);
        page.OnLeave = [before = Languages::GetCurrent().Code] { Languages::Set(before); };

        const Ref<float> coins = CreateRef<float>(1.0f);
        const Ref<bool> showsMissing = CreateRef<bool>(false);
        const Ref<Talk> talk = CreateRef<Talk>();

        Column& column = AddLowColumn(area);
        AddWords(column, TextID("Try.Hello"), WordSize, WordColor);
        AddWords(column, [coins] { return TextID("Try.Coins", { { Str::Coins, *coins } }); }, WordSize, WordColor);
        AddWords(column, TextID("Try.Number", { { Str::Number, 1234567.891 } }), WordSize, WordColor);
        for (const char* id : { "Try.OnlyEnglish", "Try.Nowhere" })
            AddWords(column, [showsMissing, id] { return *showsMissing ? TextID(id) : Text(); }, WordSize, WordColor).IsShown = [showsMissing] { return *showsMissing; };

        std::vector<Text> names;
        size_t current = 0;
        for (const Language& language : Languages::GetAll()) {
            if (language == Languages::GetCurrent())
                current = names.size();
            names.push_back(language.Name);
        }

        Row& row = AddControlRow(column);
        AddChoiceFor(row, "Language", names, [](size_t option) { Languages::Set(Languages::GetAll()[option].Code); }).Value = current;
        AddSliderFor(row, "Coins", 0.0f, 25.0f, 1.0f, [coins](float value) { *coins = value; }).Step = 0.5f;
        AddButton(row, "Start the talk", [&page, talk] {
            talk->Stop();
            *talk = page.StartDialogue(Str::TryInLanguages);
        });
        AddButton(row, "Missing texts", [showsMissing] { *showsMissing = !*showsMissing; });

        TalkBox::Add(column);
    }

    struct Ware {
        Text Name;
        int Price = 1;
        RowRef<Ware> ComesWith;

        Fields( Name, Price, ComesWith );
    };

    // The table is part of the repo, so its text also lies beside the saves until the page has put it back
    class WaresFile {
    public:
        WaresFile() {
            PutBackAfterCrash();

            std::error_code error;
            std::filesystem::create_directories(GetKeptFile().parent_path(), error);
            m_IsKept = LoadFile(GetFile(), m_Original) && !m_Original.empty() && SaveFile(GetKeptFile(), m_Original);
        }

        ~WaresFile() {
            if (!m_IsKept || !SaveFile(GetFile(), m_Original))
                return;

            std::error_code error;
            std::filesystem::remove(GetKeptFile(), error);
        }

        const std::string& GetOriginal() const { return m_Original; }

        void Write(const std::string& text) {
            if (m_IsKept)
                SaveFile(GetFile(), text);
        }

    private:
        static std::filesystem::path GetFile() { return AssetManager::GetAssetFolder() / "tables/TryWares.thebble"; }
        static std::filesystem::path GetKeptFile() { return GetSaveFile(Str::Demo).parent_path() / "TryWares.original"; }

        static void PutBackAfterCrash() {
            std::string kept;
            if (std::filesystem::exists(GetKeptFile()) && LoadFile(GetKeptFile(), kept) && !kept.empty())
                SaveFile(GetFile(), kept);
        }

        std::string m_Original;
        bool m_IsKept = false;
    };

    static Text DescribeWares() {
        std::string wares;
        for (const auto& [id, ware] : Tables::GetAll<Ware>())
            wares += ware.Name.Get() + ", " + std::to_string(ware.Price) + " coins" + (ware.ComesWith.IsEmpty() ? "" : ", with: " + ware.ComesWith->Name.Get()) + "\n";

        return wares;
    }

    static void BuildShop(StationPage& page, Panel& area) {
        const Ref<WaresFile> file = CreateRef<WaresFile>();
        const Ref<int> changes = CreateRef<int>(0);
        const Ref<std::string> expected = CreateRef<std::string>("The file is as it was");

        Column& column = AddMiddleColumn(area);
        AddWords(column, DescribeWares, 34.0f, WordColor);
        AddWords(column, [expected] { return Text(*expected); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddButton(row, "Change the file", [file, changes, expected] {
            const std::string price = std::to_string(30 + ++*changes);
            file->Write(Replace(file->GetOriginal(), "Price: 30", "Price: " + price) + "    Hat" + price + ": { Name: Hat, Price: 7, ComesWith: Rope }\n");
            *expected = "In the file: the lamp costs " + price + ", and there is a hat";
        });
        AddButton(row, "Break the file", [file, expected] {
            file->Write(file->GetOriginal().substr(0, file->GetOriginal().size() * 3 / 4) + " [");
            *expected = "The file is broken. What was there stays, and the log says why";
        });
        AddButton(row, "One wrong field", [file, expected] {
            file->Write(Replace(file->GetOriginal(), "Price: 12", "Prise: 12"));
            *expected = "In the file: the rope has a wrong field, so it costs 1";
        });
        AddButton(row, "Put it back", [file, expected] {
            file->Write(file->GetOriginal());
            *expected = "The file is as it was";
        });
    }

    // Walks, picks up and opens with the keys of the pages, because those of the demo also move the highlight
    class RoomControl : public NativeScript, public TriggeredListener<Str::TryAttack>, public TriggeredListener<Str::TryHurt> {
    public:
        void PickUp() { PickUpOrPutDown(GetEntity()); }

        void Open() {
            const Entity found = GetScene()->GetPhysics().FindNearest<OpenAndClose>(CollisionShape2D::Circle({ 0.0f, 0.0f }, ReachRadius), GetPlace(GetEntity()), { CollisionTags::Solid });
            if (found)
                found.GetScript<OpenAndClose>()->Toggle();
        }

        void Remove() {
            for (const Entity thing : GetScene()->GetPhysics().FindAll<Liftable>(CollisionShape2D::Circle({ 0.0f, 0.0f }, ReachRadius), GetPlace(GetEntity()), { CollisionTags::Solid }))
                GetScene()->RemoveEntity(thing);
        }

    protected:
        void OnUpdate(float ts) override {
            const Vec2f direction = Actions::GetAxis2D(Str::TryMove);
            GetComponent<MoverComponent2D>().Velocity = direction * 4.5f;

            AnimInstance& animator = GetAnimator(GetEntity());
            animator.SetFloat(Str::Speed, Vec2f::Magnitude(direction));
            animator.SetFacing(direction);
        }

        void OnEvent(const Triggered<Str::TryAttack>& action) override { PickUp(); }
        void OnEvent(const Triggered<Str::TryHurt>& action) override { Open(); }

    private:
        static constexpr float ReachRadius = 1.3f;
    };

    static void BuildWorkshopToTry(Scene& scene) {
        BuildWorkshop(scene);
        Entity hero = scene.FindEntity(Str::Hero);
        AddBody(hero);
        hero.GetComponent<NativeScriptComponent>().Bind<RoomControl>();
    }

    static bool IsInRooms() {
        return IsIn(Str::Workshop) || IsIn(Str::Cave) || IsIn(Str::BoilerRoom);
    }

    static void WithHero(const std::function<void(RoomControl&)>& change) {
        const Entity hero = IsInRooms() ? FindPersistent(Str::Hero) : Entity();
        if (hero && hero.GetScript<RoomControl>())
            change(*hero.GetScript<RoomControl>());
    }

    static void AddPickUp(Widget& parent) {
        AddButton(parent, "Pick up, put down", [] { WithHero([](RoomControl& hero) { hero.PickUp(); }); });
    }

    static Text DescribeRoom() {
        if (!IsInRooms())
            return {};

        std::map<std::string, int> counts;
        for (const Entity thing : FindKept())
            counts[thing.GetName()]++;

        std::string words = Scenes::GetCurrentName() + ":";
        for (const auto& [name, count] : counts)
            words += "  " + name + (count > 1 ? " [color=#FF6666]" + std::to_string(count) + " times[/color]" : "");

        return words;
    }

    static void BuildRooms(StationPage& page, Panel& area) {
        Scenes::Switch(Str::Workshop, { .NewPlaythrough = true });

        Column& column = AddDarkColumn(area);
        AddWords(column, DescribeRoom, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddPickUp(row);
        AddButton(row, "Open, close", [] { WithHero([](RoomControl& hero) { hero.Open(); }); });
        AddButton(row, "Remove what is near", [] { WithHero([](RoomControl& hero) { hero.Remove(); }); });
        AddButton(row, "Start over", [] { Scenes::Switch(Str::Workshop, { .NewPlaythrough = true }); });
    }

    struct SlotTest {
        static constexpr std::array<const char*, 3> Slots = { "Try1", "Try2", "Try3" };

        size_t Slot = 0;
        uint32_t Damages = 0;
        std::string Said = "Nothing saved yet";
        std::map<std::string, std::vector<std::string>> Kept;
        std::string Loading;

        Listener Finished;
        Listener Entered;

        std::string GetSlot() const { return Slots[Slot]; }
    };

    static void RemoveTrySlots() {
        for (const char* slot : SlotTest::Slots) {
            Saves::Remove(slot);

            std::error_code error;
            std::filesystem::remove(GetSaveFile(slot) += ".old", error);
        }
    }

    static Variables& GetPlaythrough() {
        return Storage::Get(Lifetime::Playthrough).GetValues();
    }

    static int GetScore() {
        return GetPlaythrough().Get(Str::TryScore, 0);
    }

    static std::vector<std::string> DescribeAll() {
        std::vector<std::string> all = DescribeKeptThings();
        all.push_back("Score " + std::to_string(GetScore()));

        return all;
    }

    static void LoadSlot(SlotTest& test) {
        const std::string slot = test.GetSlot();
        if (!Saves::Exists(slot)) {
            test.Said = slot + " isn't there";
            return;
        }

        const bool isAccepted = Saves::Load(slot);
        test.Said = slot + (isAccepted ? " is loading" : " was refused");
        if (isAccepted)
            test.Loading = slot;
    }

    // At once when it is there, before anybody walks on
    static void CompareLoaded(SlotTest& test) {
        const std::string slot = test.Loading;
        if (!test.Kept.contains(slot))
            test.Said = slot + " is loaded, with what was left of it";
        else if (IsSame(test.Kept[slot], DescribeAll()))
            test.Said = slot + " is loaded, [color=#8CF28C]all is as it was[/color]";
        else
            test.Said = slot + " is loaded, [color=#FF6666]something is different, see the log[/color]";
    }

    static void BuildSaves(StationPage& page, Panel& area) {
        RemoveTrySlots();
        page.OnLeave = RemoveTrySlots;
        Scenes::Switch(Str::Workshop, { .NewPlaythrough = true });

        const Ref<SlotTest> test = CreateRef<SlotTest>();
        const Ref<Talk> talk = CreateRef<Talk>();
        test->Finished = Events::Listen<SaveFinished>([told = std::weak_ptr<SlotTest>(test)](const SaveFinished& finished) {
            if (const Ref<SlotTest> test = told.lock())
                test->Said = finished.Slot + (finished.Worked ? " is saved" : " could not be saved");
        });
        test->Entered = Events::Listen<SceneEntered>([told = std::weak_ptr<SlotTest>(test)](const SceneEntered& entered) {
            const Ref<SlotTest> test = told.lock();
            if (test && entered.Entry.Reason == EntryReason::Load)
                CompareLoaded(*test);
        });

        Column& column = AddDarkColumn(area);
        AddWords(column, [test] { return Text(test->Said + "     Score " + std::to_string(GetScore())); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddChoiceFor(row, "Slot", { "Try1", "Try2", "Try3" }, [test](size_t option) { test->Slot = option; });
        AddButton(row, "Save", [test] {
            if (!IsInRooms())
                return;

            test->Kept[test->GetSlot()] = DescribeAll();
            Saves::Write(test->GetSlot());
        });
        AddButton(row, "Load", [test] { LoadSlot(*test); });
        AddButton(row, "Break the file", [test] {
            const std::string saved = ReadSave(test->GetSlot());
            if (saved.empty())
                return;

            OverwriteSave(test->GetSlot(), DamageRandomly(saved, ++test->Damages));
            test->Kept.erase(test->GetSlot());
            test->Said = test->GetSlot() + " is broken now";
        });
        AddButton(row, "Remove the file", [test] {
            Saves::Remove(test->GetSlot());
            test->Said = test->GetSlot() + " is removed";
        });

        Row& others = AddControlRow(column);
        AddPickUp(others);
        AddButton(others, "Score", [] { GetPlaythrough().Set(Str::TryScore, GetScore() + 1); });
        AddButton(others, "Barrel goes away", [] {
            const Entity barrel = IsInRooms() ? FindPersistent(Str::Barrel) : Entity();
            if (barrel && !barrel.GetParent())
                barrel.GetScene()->MoveTo(barrel, { 5.0f, 5.0f, 0.0f }, { .Seconds = 3.0f });
        });
        AddButton(others, "Talk", [&page, talk] {
            talk->Stop();
            *talk = page.StartDialogue(Str::TryLines);
        });

        Panel& said = column.Add<Panel>();
        said.IsShown = [talk] { return talk->IsRunning(); };
        TalkBox::Add(said);
    }

    // Two halves that meet in the middle
    class Curtain : public SceneTransition {
    public:
        void Draw(float covered, const Vec2f& screenSize) override {
            const Vec3f half = { screenSize.X * 0.5f * covered, screenSize.Y, 1.0f };
            for (const float middle : { half.X * 0.5f, screenSize.X - half.X * 0.5f })
                Renderer2D::DrawQuad(Vec3f(middle, screenSize.Y * 0.5f, 0.0f), half, Vec3f(), Vec4f(0.45f, 0.08f, 0.1f, 1.0f));
        }
    };

    static Ref<SceneTransition> MakeFade(float seconds, const Vec4f& color) {
        const Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        fade->Color = color;
        fade->Ease = Ease::InOutSine;
        fade->OutSeconds = fade->InSeconds = seconds;

        return fade;
    }

    struct TransitionPlan {
        size_t Kind = 0;
        bool OldRuns = true;
        bool NewRuns = true;
        bool Blocks = true;
        std::string Said;

        Ref<SceneTransition> Make() const {
            const std::vector<Ref<SceneTransition>> kinds = { nullptr, CreateRef<FadeTransition>(), MakeFade(1.5f, { 1.0f, 1.0f, 1.0f, 1.0f }), CreateRef<Curtain>(), MakeFade(0.0f, { 0.0f, 0.0f, 0.0f, 1.0f }) };
            const Ref<SceneTransition> transition = kinds[Kind];
            if (transition) {
                transition->OldSceneRuns = OldRuns;
                transition->NewSceneRuns = NewRuns;
                transition->BlocksActions = Blocks;
            }

            return transition;
        }
    };

    static bool SwitchToOther(const TransitionPlan& plan) {
        return Scenes::Switch(IsIn(Str::FirstRoom) ? Str::SecondRoom : Str::FirstRoom, { .Transition = plan.Make() });
    }

    static void BuildTransitions(StationPage& page, Panel& area) {
        Scenes::Switch(Str::FirstRoom);

        const Ref<TransitionPlan> plan = CreateRef<TransitionPlan>();
        Column& column = AddLowColumn(area);
        AddWords(column, [plan] { return Text(Scenes::GetCurrentName() + (Scenes::IsSwitching() ? ", switching" : "") + "     " + plan->Said); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddChoiceFor(row, "Kind", { "At once", "Fade", "Slow and white", "Curtain", "Fade of 0 seconds" }, [plan](size_t option) { plan->Kind = option; });
        AddToggle(row, "Old scene runs", true, [plan](bool isOn) { plan->OldRuns = isOn; });
        AddToggle(row, "New scene runs", true, [plan](bool isOn) { plan->NewRuns = isOn; });
        AddToggle(row, "Blocks keys", true, [plan](bool isOn) { plan->Blocks = isOn; });

        const auto switchTwice = [&page, plan](float secondsBetween) {
            plan->Said = SwitchToOther(*plan) ? "The first was taken" : "The first was refused";
            page.After(secondsBetween, [plan] { plan->Said += SwitchToOther(*plan) ? ", the second too" : ", the second was refused"; });
        };
        Row& others = AddControlRow(column);
        AddButton(others, "Switch", [plan] { plan->Said = SwitchToOther(*plan) ? "It was taken" : "It was refused"; });
        AddButton(others, "Again while it covers", [switchTwice] { switchTwice(0.1f); });
        AddButton(others, "Again while it opens", [switchTwice] { switchTwice(0.4f); });
        AddButton(others, "Begin this one again", [plan] { plan->Said = Scenes::Reload(plan->Make()) ? "It was taken" : "It was refused"; });
    }

    void RegisterTryRooms() {
        RegisterHitting();
        RegisterCarrying();
        RegisterOpening();
        RegisterSounds();
        RegisterWalking();
        RegisterTypes<RoomControl>();
    }

    std::vector<SceneFunction> ListSavedScenes() {
        return {
            { Str::LanguageRoom, BuildLanguageRoom },
            { Str::Workshop, BuildWorkshopToTry },
            { Str::Cave, BuildCave },
            { Str::BoilerRoom, BuildBoilerRoom }
        };
    }

    StationPart MakeSavedStations() {
        return { "13. Words, tables and saves", {
            { "Languages", "The language changed while words are shown",
              "Start the talk, and change the language meanwhile. Move the slider in each language. Then look at the missing texts.",
              "All words change at once, also those in the world. No letter is a box. Polish has another word for 1, 2, 5 and 1.5. A missing text is in English, or shows its name.",
              KeysAndMouse, BuildLanguages, StationBelow::Scene },
            { "Shop", "A table that changes while the game runs",
              "Press a button, go to another app and come back. Do that with each button, in any order.",
              "The shop is as the file says as soon as you are back. A broken file changes nothing, and nothing crashes.",
              KeysAndMouse, BuildShop },
            { "Saves", "Save, load and a broken save",
              "Walk, W A S D or the right stick, and save to all three. Load while the barrel moves, in a talk, and while you carry something. Break a file and load it.",
              "Everything is as it was when you saved. A broken save is refused, or loads what is left of it. Nothing crashes.",
              KeysStickMouse, BuildSaves, StationBelow::Scene },
            { "Rooms", "Rooms that remember",
              "Carry things through the doors with W A S D or the right stick. J or right shoulder picks up and puts down, K or left shoulder opens. Go round all three rooms.",
              "Each thing is where you left it, once. What is removed stays away, what is open stays open. Start over brings all back.",
              KeysStickMouse, BuildRooms, StationBelow::Scene },
            { "Transitions", "Each kind of transition, and a switch in the middle of one",
              "Try each kind with each switch, and press the buttons quickly.",
              "You always end in one of the two rooms, and see it. Nothing stays black, and the buttons work again.",
              KeysAndMouse, BuildTransitions, StationBelow::Scene }
        } };
    }
}
