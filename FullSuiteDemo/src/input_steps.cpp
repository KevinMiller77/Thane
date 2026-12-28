#include <director.h>
#include <show_input.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Input[] = "24. Input";
    }

    Str( ShowInput );

    Str( Hit       );
    Str( Eat       );
    Str( Dash      );
    Str( Fire      );
    Str( Go        );
    Str( Read      );

    Str( Walker    );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float ShortPress = 0.1f;

    static constexpr float EatSeconds = 0.6f;
    static constexpr float DashSeconds = 0.3f;
    static constexpr float FireDelay = 0.4f;
    static constexpr float FireEvery = 0.1f;

    static Ref<ActionSet> MakeWorldSet() {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ Str::Hit, { KeyCode::F, GamepadCode::South, GamepadCode::RightTrigger } });
        set->Add({ Str::Eat, { KeyCode::G, GamepadCode::North }, ActionWhen::Hold(EatSeconds) });
        set->Add({ Str::Dash, { KeyCode::H }, ActionWhen::DoubleTap(DashSeconds) });
        set->Add({ Str::Fire, { KeyCode::T }, ActionWhen::Repeat(FireDelay, FireEvery) });
        set->Add({ Str::Go, ActionKind::Axis2D, { ActionInput::Axis2D(KeyCode::I, KeyCode::K, KeyCode::J, KeyCode::L), GamepadCode::LeftStick } });

        return set;
    }

    static Ref<ActionSet> MakeMenuSet(ActionBlocks blocks) {
        const Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetBlocks(blocks);
        set->Add({ Str::Read, { KeyCode::F } });

        return set;
    }

    // Counts each moment of each action, and lets its box jump
    struct HeardInput {
        static constexpr size_t MomentCount = 4;

        std::map<std::pair<std::string, ActionMoment>, int> Counts;
        float HeldTime = 0.0f;

        Ref<ActionSet> World = MakeWorldSet();
        Ref<ActionSet> Menu;

        std::vector<Listener> Listeners;

        void Hear(const std::vector<std::string>& names);
        void Forget() { Counts.clear(); }
        bool HearsMenu() const { return Listeners.size() > MomentCount; }
        int Count(const std::string& name, ActionMoment moment) const;
        bool Has(const std::string& name, int started, int triggered, int stopped, int canceled) const;
    };

    void HeardInput::Hear(const std::vector<std::string>& names) {
        for (const ActionMoment moment : { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped, ActionMoment::Canceled }) {
            Listeners.push_back(Actions::Listen(names, moment, [this, moment](const ActionEvent& action) {
                Counts[{ action.Name, moment }]++;
                if (moment == ActionMoment::Stopped)
                    HeldTime = action.HeldTime;

                const Entity box = FindByName(action.Name);
                if (moment == ActionMoment::Triggered && box)
                    Scenes::GetCurrent()->AnimateValue(box, &TransformComponent::Scale, Vec3f(1.2f, 1.2f, 1.0f), { .Seconds = 0.3f, .Ease = Ease::OutQuad, .From = Vec3f(1.9f, 1.9f, 1.0f) });
            }));
        }
    }

    int HeardInput::Count(const std::string& name, ActionMoment moment) const {
        const auto found = Counts.find({ name, moment });
        return found != Counts.end() ? found->second : 0;
    }

    bool HeardInput::Has(const std::string& name, int started, int triggered, int stopped, int canceled) const {
        const std::vector<int> wanted = { started, triggered, stopped, canceled };
        const std::vector<int> heard = { Count(name, ActionMoment::Started), Count(name, ActionMoment::Triggered), Count(name, ActionMoment::Stopped), Count(name, ActionMoment::Canceled) };
        if (heard == wanted)
            return true;

        LOG_ERR("[Demo] %s: started %d, triggered %d, stopped %d, canceled %d\n", name.c_str(), heard[0], heard[1], heard[2], heard[3]);
        return false;
    }

    // What the window tells a layer of the game
    class HearWindow : public Layer {
    public:
        int Lost = 0;
        int Back = 0;
        Vec2u NewSize;

    protected:
        void OnPlatformEvent(Event& event) override {
            Lost += event.GetEventType() == EventType::WindowLostFocus ? 1 : 0;
            Back += event.GetEventType() == EventType::WindowFocus ? 1 : 0;
            if (event.GetEventType() == EventType::WindowResize)
                NewSize = static_cast<WindowResizeEvent&>(event).GetScreenSize();
        }
    };

    void WalkByAction::OnUpdate(float ts) {
        static constexpr float WalkSpeed = 3.0f;

        const Vec2f axis = Actions::GetAxis2D(Str::Go);
        GetComponent<TransformComponent>().Translation += Vec3f(axis.X, axis.Y, 0.0f) * WalkSpeed * ts;
    }

    void Director::HoldKey(const Words& words, KeyCode key, float seconds) {
        Do(words, 0.0f, [key] { SendKey(key, true); });
        Watch(words, seconds);
        Do(words, 0.0f, [key] { SendKey(key, false); });
        Watch(words, ShortPress);
    }

    void Director::WriteInput() {
        const Ref<HeardInput> heard = CreateRef<HeardInput>();
        const Words begin = { Titles::Input, "Keys and a gamepad. The show sends both, and each box jumps when its action counts.", "scenes/Show/ShowInput.thicket" };
        Do(begin, 0.0f, [heard] {
            Actions::Push(heard->World);
            heard->Hear({ Str::Hit, Str::Eat, Str::Dash, Str::Fire });
        });
        OpenScene(begin, Str::ShowInput);
        Do(begin, 0.0f, [] {
            for (const std::string name : { Str::Hit, Str::Eat, Str::Dash, Str::Fire })
                FindByName(name + "Words").GetComponent<TextComponent>().Text = name + " {" + name + "}";
        });
        WaitForFade(begin);

        WriteRules(heard);
        WriteAxes(heard);
        WriteSets(heard);
        WriteWindow(heard);

        Do(begin, 0.0f, [heard] {
            Actions::Pop(heard->World);
            heard->Listeners.clear();
        });
    }

    void Director::WriteRules(const Ref<HeardInput>& heard) {
        const auto forget = [this, heard](const Words& words) { Do(words, 0.0f, [heard] { heard->Forget(); }); };

        const Words press = { Titles::Input, "Hit counts at once, and only once, however long the key is down.", "set->Add( { Str::Hit, { KeyCode::F, GamepadCode::South } } );" };
        forget(press);
        HoldKey(press, KeyCode::F, 0.5f);
        Check(press, ReadSeconds, "One press counts once", [heard] { return heard->Has(Str::Hit, 1, 1, 1, 0); });
        Check(press, ReadSeconds, "It knows that it was held for 0.5 s", [heard] { return IsNear(heard->HeldTime, 0.5f, 0.06f); });

        const Words hold = { Titles::Input, "Eat has to be held for 0.6 seconds. First too short, then long enough.", "ActionWhen::Hold( 0.6f )" };
        forget(hold);
        HoldKey(hold, KeyCode::G, 0.2f);
        Check(hold, ReadSeconds, "Held too short, it is canceled", [heard] { return heard->Has(Str::Eat, 1, 0, 0, 1); });
        forget(hold);
        const Ref<float> progress = CreateRef<float>(0.0f);
        Do(hold, 0.0f, [] { SendKey(KeyCode::G, true); });
        Watch(hold, EatSeconds / 2.0f);
        Do(hold, 0.0f, [progress] { *progress = Actions::GetProgress(Str::Eat); });
        Watch(hold, EatSeconds);
        Do(hold, 0.0f, [] { SendKey(KeyCode::G, false); });
        Watch(hold, ShortPress);
        Check(hold, ReadSeconds, "Held long enough, it counts once", [heard] { return heard->Has(Str::Eat, 1, 1, 1, 0); });
        Check(hold, ReadSeconds, "Halfway its ring is half full", [progress] { return IsNear(*progress, 0.5f, 0.1f); });

        const Words dash = { Titles::Input, "Dash needs two presses within 0.3 seconds. One is not enough, two are.", "ActionWhen::DoubleTap( 0.3f )" };
        forget(dash);
        Tap(dash, KeyCode::H, 1);
        Watch(dash, 0.5f);
        Check(dash, ReadSeconds, "One tap is no dash", [heard] { return heard->Has(Str::Dash, 1, 0, 0, 1); });
        forget(dash);
        Tap(dash, KeyCode::H, 2);
        Check(dash, ReadSeconds, "Two quick ones are", [heard] { return heard->Has(Str::Dash, 1, 1, 1, 0); });

        const Words fire = { Titles::Input, "Fire is held for a second. Once at once, again after 0.4 seconds, then ten times a second.", "ActionWhen::Repeat( 0.4f, 0.1f )" };
        forget(fire);
        HoldKey(fire, KeyCode::T, 1.05f);
        Check(fire, ReadSeconds, "A second of fire is 8 shots", [heard] { return std::abs(heard->Count(Str::Fire, ActionMoment::Triggered) - 8) <= 1 && heard->Count(Str::Fire, ActionMoment::Started) == 1; });
    }

    void Director::WriteAxes(const Ref<HeardInput>& heard) {
        const Words keys = { Titles::Input, "Four keys are one direction. Up and right together aren't faster than one alone.", "Actions::GetAxis2D( Str::Go )" };
        const Ref<Vec2f> axis = CreateRef<Vec2f>();
        const auto look = [this, axis](const Words& words) {
            Watch(words, 0.6f);
            Do(words, 0.0f, [axis] { *axis = Actions::GetAxis2D(Str::Go); });
        };

        const Ref<Vec2f> start = CreateRef<Vec2f>();
        Do(keys, 0.0f, [start] {
            *start = GetPlace(FindByName(Str::Walker));
            SendKey(KeyCode::I, true);
            SendKey(KeyCode::L, true);
        });
        look(keys);
        Do(keys, 0.0f, [] {
            SendKey(KeyCode::I, false);
            SendKey(KeyCode::L, false);
        });
        Watch(keys, ShortPress);
        Check(keys, ReadSeconds, "Two keys go slanted, at full speed", [axis] { return axis->X > 0.0f && IsNear(axis->X, axis->Y, 0.001f) && IsNear(Vec2f::Magnitude(*axis), 1.0f, 0.01f); });
        Check(keys, ReadSeconds, "The box went there and rests", [start] {
            const Vec2f way = GetPlace(FindByName(Str::Walker)) - *start;
            return way.X > 0.5f && IsNear(way.X, way.Y) && Actions::GetAxis2D(Str::Go) == Vec2f();
        });

        const Words stick = { Titles::Input, "Now a gamepad. Its stick hardly touched is nothing, half way is half, and near the edge is all.", "DeadZone { .RestsUpTo = 0.1f, .MovesFrom = 0.15f, .FullFrom = 0.925f }" };
        const Ref<std::vector<float>> amounts = CreateRef<std::vector<float>>();
        Do(stick, 0.0f, [] {
            GamepadFoundEvent found(0, GamepadKind::Xbox);
            Application::Get()->InjectEvent(found);
        });
        for (const float amount : { 0.08f, 0.55f, 0.95f, 0.0f }) {
            Do(stick, 0.0f, [amount] { SendPad(GamepadCode::LeftStick, { -amount, 0.0f }); });
            Watch(stick, 0.4f);
            Do(stick, 0.0f, [amounts] { amounts->push_back(Actions::GetAxis2D(Str::Go).X); });
        }
        Check(stick, ReadSeconds, "Nothing, half, all, nothing", [amounts] {
            return amounts->size() == 4 && amounts->at(0) == 0.0f && IsNear(amounts->at(1), -0.55f, 0.1f) && IsNear(amounts->at(2), -1.0f, 0.001f) && amounts->at(3) == 0.0f;
        });

        const Words trigger = { Titles::Input, "A trigger counts as pressed from the middle on. A finger that trembles there doesn't hit twice.", "PressPoint { .PressedFrom = 0.5f, .LetGoBelow = 0.4f }" };
        Do(trigger, 0.0f, [heard] { heard->Forget(); });
        const Ref<int> early = CreateRef<int>(0);
        for (const float amount : { 0.42f, 0.55f, 0.45f, 0.55f, 0.0f }) {
            Do(trigger, 0.0f, [amount] { SendPad(GamepadCode::RightTrigger, { amount, 0.0f }); });
            Watch(trigger, 0.15f);
            if (amount == 0.42f)
                Do(trigger, 0.0f, [heard, early] { *early = heard->Count(Str::Hit, ActionMoment::Started); });
        }
        Check(trigger, ReadSeconds, "The trigger hits once", [heard, early] { return *early == 0 && heard->Has(Str::Hit, 1, 1, 1, 0); });
    }

    void Director::WriteSets(const Ref<HeardInput>& heard) {
        const auto open = [this, heard](const Words& words, ActionBlocks blocks) {
            Do(words, 0.0f, [heard, blocks] {
                heard->Forget();
                heard->Menu = MakeMenuSet(blocks);
                Actions::Push(heard->Menu);
                if (!heard->HearsMenu())
                    heard->Hear({ Str::Read });
            });
            Watch(words, ShortPress);
            Tap(words, KeyCode::F, 1);
            HoldKey(words, KeyCode::G, EatSeconds + 0.2f);
        };
        const auto close = [this, heard](const Words& words) {
            Do(words, 0.0f, [heard] { Actions::Pop(heard->Menu); });
            Watch(words, ShortPress);
        };

        const Words above = { Titles::Input, "A second set lies on top and has the key of Hit too. The top one gets it, the rest still counts.", "set->SetBlocks( ActionBlocks::SameInputs );" };
        open(above, ActionBlocks::SameInputs);
        Check(above, ReadSeconds, "Only the shared key goes to the top", [heard] { return heard->Has(Str::Read, 1, 1, 1, 0) && heard->Has(Str::Hit, 0, 0, 0, 0) && heard->Has(Str::Eat, 1, 1, 1, 0); });
        close(above);

        const Words everything = { Titles::Input, "The same, but the top one blocks everything below, as a menu does.", "set->SetBlocks( ActionBlocks::Everything );" };
        open(everything, ActionBlocks::Everything);
        Check(everything, ReadSeconds, "Nothing below hears anything", [heard] { return heard->Has(Str::Read, 1, 1, 1, 0) && heard->Has(Str::Hit, 0, 0, 0, 0) && heard->Has(Str::Eat, 0, 0, 0, 0); });
        close(everything);
        Tap(everything, KeyCode::F, 1);
        Check(everything, ReadSeconds, "Without it the key hits again", [heard] { return heard->Has(Str::Read, 1, 1, 1, 0) && heard->Has(Str::Hit, 1, 1, 1, 0); });

        const Words pictures = { Titles::Input, "The words below the boxes show the key of the action. A press on the gamepad, and they show its buttons.", "text.RichText = true;   \"Hit {Hit}\"" };
        Check(pictures, ReadSeconds, "After a key it shows the key", [] { return Actions::GetDevice() == InputDevice::KeyboardAndMouse && InputPrompts::GetText(std::string(Str::Hit)) == "F"; });
        Do(pictures, 0.0f, [] { SendPad(GamepadCode::South, { 1.0f, 0.0f }); });
        Watch(pictures, ShortPress);
        Do(pictures, 0.0f, [] { SendPad(GamepadCode::South, {}); });
        Watch(pictures, ShortPress);
        Check(pictures, ReadSeconds, "After the gamepad it shows its button", [] {
            return Actions::GetDevice() == InputDevice::Gamepad && Actions::GetGamepadKind() == GamepadKind::Xbox && InputPrompts::GetInputs(Str::Hit).front() == InputCode(GamepadCode::South) && InputPrompts::GetPicture(std::string(Str::Hit)) != nullptr;
        });
        Tap(pictures, KeyCode::H, 1);
        Do(pictures, 0.0f, [] {
            GamepadLostEvent lost(0);
            Application::Get()->InjectEvent(lost);
        });
    }

    void Director::WriteWindow(const Ref<HeardInput>& heard) {
        const Ref<HearWindow> window = CreateRef<HearWindow>();
        const Words focus = { Titles::Input, "The key is down when another window comes to the front. The game never sees it let go, so the engine lets go.", "void OnPlatformEvent( Event& event ) override;" };
        Do(focus, 0.0f, [heard, window] {
            Application::Get()->PushOverlay(window);
            heard->Forget();
            SendKey(KeyCode::F, true);
        });
        Watch(focus, 0.3f);
        Do(focus, 0.0f, [] {
            WindowLostFocusEvent lost;
            Application::Get()->OnEvent(lost);
        });
        Watch(focus, 0.3f);
        Check(focus, ReadSeconds, "Without the window no key stays down", [heard, window] { return window->Lost == 1 && !Actions::IsHeld(Str::Hit) && heard->Count(Str::Hit, ActionMoment::Started) == 1 && heard->Count(Str::Hit, ActionMoment::Triggered) == 1; });

        const Words back = { Titles::Input, "Back again. The next press counts as always.", "" };
        Do(back, 0.0f, [heard] {
            SendKey(KeyCode::F, false);
            WindowFocusEvent focused;
            Application::Get()->OnEvent(focused);
            heard->Forget();
        });
        Watch(back, ShortPress);
        Tap(back, KeyCode::F, 1);
        Check(back, ReadSeconds, "Back in the window keys count again", [heard, window] { return window->Back == 1 && heard->Has(Str::Hit, 1, 1, 1, 0); });

        const Words size = { Titles::Input, "The window gets another size for a moment. The layer is told, and the camera shows more to the sides.", "window->SetWindowSize( 1400, 600 );" };
        const Ref<Vec2u> before = CreateRef<Vec2u>();
        const auto setSize = [](const Vec2u& wanted) {
            if (Application::Get()->GetWindow()->IsWindowed())
                Application::Get()->GetWindow()->SetWindowSize(wanted.X, wanted.Y);
        };
        Do(size, 0.0f, [before, setSize] {
            *before = { Application::Get()->GetWindow()->GetWidth(), Application::Get()->GetWindow()->GetHeight() };
            setSize({ 1400, 600 });
        });
        Watch(size, 0.5f);
        Check(size, 0.0f, "A new size is told, and the scene fits it", [window] {
            const Vec2f view = Scenes::GetCurrent()->GetViewportSize();
            return !Application::Get()->GetWindow()->IsWindowed() || (window->NewSize == Vec2u(1400, 600) && IsNear(view.X / view.Y, 1400.0f / 600.0f, 0.01f));
        });
        Do(size, 0.0f, [before, setSize] { setSize(*before); });
        Watch(size, 0.5f);
        Do(size, 0.0f, [window] { Application::Get()->PopOverlay(window); });
    }
}
