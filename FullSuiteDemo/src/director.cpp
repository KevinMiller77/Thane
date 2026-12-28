#include <director.h>
#include <carrying.h>
#include <opening.h>
#include <show_things.h>
#include <walking.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace Thane;

namespace Demo {
    Str( Speed );

    Str( ShowActionSet );

    static constexpr char HiddenSetBy[] = "THANE_DEBUG_BACKGROUND";
    static constexpr char ShowHelp[] = "{PauseShow} pause     {SkipStep} skip     {StartWalking} walk     {OpenMenu} menu";
    static constexpr char PausedHelp[] = "PAUSED     {PauseShow} go on";
    static constexpr char WalkingHelp[] = "{Move} walk     {Attack} attack     {Use} open or close     {PickUp} pick up or put down     {ShowShapes} collision shapes     {HideLabels} labels     {OpenMenu} menu";

    static constexpr float FriendDistance = 1.5f;
    static constexpr float TravelSeconds = 2.0f;
    static constexpr float ProofSeconds = 7.0f;

    static constexpr float PanelHeight = 170.0f;
    static constexpr float WalkingPanelHeight = 44.0f;
    static constexpr float ProofsWidth = 360.0f;
    static constexpr float ProofHeight = 23.0f;
    static constexpr size_t ShownProofs = 8;
    static constexpr size_t MostLabels = 60;

    static constexpr int LabelLayer = 50;
    static constexpr int PanelLayer = 100;

    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f Gray = { 0.7f, 0.7f, 0.7f, 1.0f };
    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f Green = { 0.55f, 0.95f, 0.55f, 1.0f };
    static const Vec4f Dark = { 0.03f, 0.04f, 0.07f, 0.88f };

    void Director::OnAttach() {
        RegisterHitting();
        RegisterOddValues();
        RegisterCarrying();
        RegisterOpening();
        RegisterSounds();
        RegisterWalking();
        RegisterShowThings();

        UseFade();

        m_Mode = ShowMode::Read();
        SetSilent(m_Mode.IsFast || std::getenv(HiddenSetBy));

        LoadVolumes();

        m_ShowActions = AssetManager::Load<ActionSet>(Str::ShowActionSet);
        if (!m_Mode.IsWalking)
            Actions::Push(m_ShowActions);

        m_Earlier = GetProgress();
        if (m_Earlier.Step == 0)
            RemoveOldSaves();

        WriteSteps();
        m_Current = m_Earlier.Step;
    }

    void Director::OnDetach() {
        Actions::Pop(m_ShowActions);
        m_RoomSounds.Stop();
        StopSounds();
        RemoveMadeFiles();
    }

    static float GetFadeSeconds() {
        return ShowMode::Read().IsFast ? 0.15f : 0.5f;
    }

    void Director::UseFade() {
        Ref<FadeTransition> fade = CreateRef<FadeTransition>();
        fade->OutSeconds = fade->InSeconds = GetFadeSeconds();
        Scenes::SetTransition(fade);
    }

    void Director::WaitForFade(const Words& words) {
        m_Steps.push_back({ words, [this] { m_FadeWait = GetFadeSeconds(); }, [this](float ts) { return (m_FadeWait -= ts) < 0.0f; } });
    }

    void Director::Say(const Words& words, float seconds) {
        m_Steps.push_back({ words, nullptr, nullptr, seconds });
    }

    void Director::Do(const Words& words, float seconds, const std::function<void()>& begin) {
        m_Steps.push_back({ words, begin, nullptr, seconds });
    }

    void Director::Walk(const Words& words, const Vec2f& target, float seconds) {
        m_Steps.push_back({ words, [this, target] { m_WalkTarget = target; }, [this](float ts) { return MoveTowards(FindPersistent(Str::Hero), m_WalkTarget, 0.0f, ts); }, seconds });
    }

    void Director::HitBarrel(const Words& words, int left) {
        const auto begin = [] {
            Entity hero = FindPersistent(Str::Hero);
            hero.GetComponent<SpriteAnimatorComponent>().Animator->SetFacing({ 0.0f, -1.0f });
            AddBody(hero);
        };

        const auto isDone = [left](float ts) {
            Entity hero = FindPersistent(Str::Hero);
            if (!hero.HasComponent<MoverComponent2D>())
                return true;

            const bool isHit = FindPersistent(Str::Barrel).GetComponent<Hits>().Left <= left;
            if (!isHit)
                Act(hero, Str::Attack);
            if (!isHit || IsActing(hero))
                return false;

            RemoveBody(hero);
            return true;
        };

        m_Steps.push_back({ words, begin, isDone, 4.0f });
    }

    void Director::Travel(const Words& words, const std::string& scene) {
        Walk(words, scene == Str::Cave ? EastDoor : WestDoor);

        Words withCode = words;
        withCode.Code = "Scenes::Switch( \"" + scene + "\" );";
        m_Steps.push_back({ withCode, [scene] { Scenes::Switch(scene); }, [scene](float ts) { return Scenes::GetCurrentName() == scene && !Scenes::IsSwitching(); }, TravelSeconds });
    }

    void Director::Prove(const Words& words, const std::string& proof, const std::function<bool()>& isTrue) {
        Check(words, ProofSeconds, proof, isTrue);
    }

    void Director::Check(const Words& words, float seconds, const std::string& proof, const std::function<bool()>& isTrue) {
        Do(words, seconds, [this, proof, isTrue] {
            m_Proofs.push_back({ proof, isTrue() });
            LOG_INF("[Demo] %s: %s\n", m_Proofs.back().IsTrue ? "YES" : "NO", proof.c_str());
            std::fflush(stdout);
            PlaySound(m_Proofs.back().IsTrue ? Str::ShowYes : Str::ShowNo);
        });
    }

    // Goes on after the time too, so the check behind it says NO instead of waiting without end
    void Director::WaitFor(const Words& words, float mostSeconds, const std::function<bool()>& isDone) {
        m_Steps.push_back({ words, nullptr, [this, mostSeconds, isDone](float ts) { return m_StepTime >= mostSeconds || isDone(); } });
    }

    void Director::Watch(const Words& words, float seconds) {
        WaitFor(words, seconds, [] { return false; });
    }

    void Director::OpenScene(const Words& words, const std::string& scene) {
        static constexpr float MostSeconds = 10.0f;

        Do(words, 0.0f, [scene] { Scenes::Switch(scene, { .NewPlaythrough = true }); });
        WaitFor(words, MostSeconds, [scene] { return Scenes::GetCurrentName() == scene && !Scenes::IsSwitching(); });
    }

    void Director::WriteEnd() {
        const Words words = { "The end of the show", "Each NO is on the right. The same line stands at the end of the log.", "" };
        Do(words, 0.0f, [this] {
            const Progress all = GetProgressAfterThis();
            LOG_INF("[Demo] %zu YES, %zu NO\n", all.Yes, all.No);
            std::fflush(stdout);

            if (m_Mode.IsFast)
                Application::Get()->RequestExit(all.No == 0 && all.Yes > 0 ? 0 : 1);
        });
        Say(words, 0.0f);
    }

    void Director::OnUpdate(float ts) {
        Scene* scene = Scenes::GetCurrent();
        if (!scene)
            return;

        m_RoomSounds.OnUpdate(ts);

        if (m_WantsToWalk)
            StopShow();
        else if (!m_IsPaused && !m_Mode.IsWalking && !Scenes::IsPaused())
            MoveOn(ts);

        ShowPanel();
        ShowLabels(*scene);
        ShowArrow(*scene);
    }

    void Director::MoveOn(float ts) {
        const bool waitsForStart = m_Current == 0 && !m_HasBegun && Scenes::IsSwitching();
        if (waitsForStart)
            return;

        const Step& step = m_Steps[m_Current];
        if (!m_HasBegun) {
            LOG_INF("[Demo] Step %zu of %zu: %s\n", m_Current + 1, m_Steps.size(), step.Shown.Text.c_str());
            std::fflush(stdout);
        }
        if (!m_HasBegun && step.Begin)
            step.Begin();

        m_HasBegun = true;
        m_StepTime += ts;

        const bool isDone = !step.IsDone || step.IsDone(ts);
        const bool isRead = m_StepTime >= step.Seconds || m_Mode.IsFast || (m_IsSkipping && !step.IsDone);
        const bool isLast = m_Current + 1 == m_Steps.size();
        if (isDone && isRead && !isLast) {
            m_Current++;
            m_StepTime = 0.0f;
            m_HasBegun = m_IsSkipping = false;
        }

        Entity hero = FindPersistent(Str::Hero), companion = FindPersistent(Str::Friend);
        if (hero && companion && !m_IsFriendStill)
            MoveTowards(companion, GetPlace(hero), FriendDistance, ts);
    }

    bool Director::MoveTowards(Entity walker, const Vec2f& target, float distance, float ts) {
        const Vec2f way = target - GetPlace(walker);
        const float length = Vec2f::Magnitude(way), left = length - distance;
        const bool isThere = left <= 0.01f;

        AnimInstance& animator = *walker.GetComponent<SpriteAnimatorComponent>().Animator;
        animator.SetFloat(Str::Speed, isThere ? 0.0f : 1.0f);
        if (isThere)
            return true;

        const Vec2f direction = { way.X / length, way.Y / length };
        const float step = std::min(left, (m_Mode.IsFast ? 3.0f : 1.0f) * WalkSpeed * ts);
        animator.SetFacing(direction);
        Place(walker, GetPlace(walker) + Vec2f(direction.X * step, direction.Y * step));

        return false;
    }

    void Director::OnEvent(const Triggered<Str::StartWalking>& action) {
        m_WantsToWalk = true;
        PlaySound(Str::ShowClick);
    }

    void Director::OnEvent(const Triggered<Str::PauseShow>& action) {
        m_IsPaused = !m_IsPaused;
        PlaySound(Str::ShowClick);
    }

    void Director::OnEvent(const Triggered<Str::SkipStep>& action) {
        m_IsSkipping = true;
        PlaySound(Str::ShowClick);
    }

    void Director::OnEvent(const Triggered<Str::ShowShapes>& action) {
        ShapeOutlines::SetEnabled(!ShapeOutlines::IsEnabled());
        PlaySound(Str::ShowClick);
    }

    void Director::OnEvent(const Triggered<Str::HideLabels>& action) {
        m_AreLabelsHidden = !m_AreLabelsHidden;
        PlaySound(Str::ShowClick);
    }

    void Director::OnEvent(const Triggered<Str::OpenMenu>& action) {
        if (Scenes::IsSwitching() || AppStates::Has<PauseMenu>())
            return;

        PlaySound(Str::ShowClick);
        AppStates::Push(CreateRef<PauseMenu>());
    }

    // The show may have left the hero inside a wall or with a full hand, so walking starts with a new game
    void Director::StopShow() {
        UseFade();
        if (!Scenes::StartOver())
            return;

        Actions::Pop(m_ShowActions);
        m_WantsToWalk = false;
        m_Mode.IsWalking = true;
        m_PointsAt.clear();
    }

    void Director::OnEvent(const SceneEntered& entered) {
        m_Labels.clear();
        m_Arrow = {};
        AddPanel(entered.Scene);
        if (entered.Entry.Reason == EntryReason::Load)
            m_Loads = std::max(m_Loads - 1, 0);

        Entity hero = entered.Scene.FindPersistent(Str::Hero), companion = entered.Scene.FindPersistent(Str::Friend);
        if (hero && m_Mode.IsWalking)
            StartWalking(hero);
        if (hero && companion && entered.Entry.Reason != EntryReason::Load)
            Place(companion, GetPlace(hero) + Vec2f(GetPlace(hero).X < WestDoor.X + 1.0f ? FriendDistance : -FriendDistance, 0.0f));
    }

    void Director::OnEvent(const SaveFinished& finished) {
        m_Saves[finished.Slot] = finished.Worked;
    }

    void Director::OnEvent(const PartChosen& chosen) {
        if (m_Mode.IsWalking)
            Actions::Push(m_ShowActions);
        m_Mode = { .Part = chosen.Name };
        m_Mode.KeepForNextStart();

        m_Earlier = {};
        SetProgress(m_Earlier);
        RemoveOldSaves();

        m_Steps.clear();
        m_Proofs.clear();
        m_Current = 0;
        m_StepTime = 0.0f;
        m_HasBegun = m_IsPaused = m_IsSkipping = m_IsFriendStill = m_AreLabelsHidden = false;
        m_PointsAt.clear();
        WriteSteps();

        UseFade();
        Scenes::Switch(Str::Workshop, { .NewPlaythrough = true });
    }

    static Entity AddOverlay(Scene& scene, const std::string& name) {
        Entity overlay = scene.CreateEntity(name);
        overlay.AddComponent<ScreenOverlayComponent>();
        overlay.AddComponent<SpriteRendererComponent>(Dark).SortLayer = PanelLayer;

        return overlay;
    }

    static Entity AddOverlayText(Scene& scene, const std::string& name, float size, const Vec4f& color) {
        Entity overlay = scene.CreateEntity(name);
        overlay.AddComponent<ScreenOverlayComponent>();

        auto& text = overlay.AddComponent<TextComponent>("", size);
        text.Color = color;
        text.SortLayer = PanelLayer + 1;

        return overlay;
    }

    void Director::AddPanel(Scene& scene) {
        m_Panel = AddOverlay(scene, "Panel");
        m_Title = AddOverlayText(scene, "PanelTitle", 26.0f, Yellow);
        m_Text = AddOverlayText(scene, "PanelText", 22.0f, White);
        m_Code = AddOverlayText(scene, "PanelCode", 20.0f, Green);
        m_Help = AddOverlayText(scene, "PanelHelp", 15.0f, Gray);

        m_Help.GetComponent<TextComponent>().RichText = true;

        m_ProofsBack = AddOverlay(scene, "ProofsBack");
        m_ProofsText = AddOverlayText(scene, "Proofs", 18.0f, White);
        m_ProofsText.GetComponent<TextComponent>().RichText = true;

        ShowPanel();
    }

    static void Stretch(Entity overlay, const Vec2f& corner, const Vec2f& size) {
        auto& transform = overlay.GetComponent<TransformComponent>();
        transform.Translation = { corner.X + size.X * 0.5f, corner.Y + size.Y * 0.5f, 0.0f };
        transform.Scale = { size.X, size.Y, 1.0f };
    }

    void Director::ShowPanel() {
        const Ref<Window> window = Application::Get()->GetWindow();
        const Vec2f size = { (float)window->GetWidth(), (float)window->GetHeight() };
        if (m_Mode.IsWalking) {
            Stretch(m_Panel, { 0.0f, 0.0f }, { size.X, WalkingPanelHeight });
            Place(m_Text, { 24.0f, 15.0f });
            for (Entity unused : { m_Title, m_Code, m_Help, m_ProofsText })
                unused.GetComponent<TextComponent>().Text = "";
            m_Text.GetComponent<TextComponent>().Text = WalkingHelp;
            m_Text.GetComponent<TextComponent>().MaxWidth = 0.0f;
            m_Text.GetComponent<TextComponent>().RichText = true;
            Stretch(m_ProofsBack, { 0.0f, 0.0f }, { 0.0f, 0.0f });
            return;
        }

        const Words& words = m_Steps[m_Current].Shown;
        Stretch(m_Panel, { 0.0f, 0.0f }, { size.X, PanelHeight });
        Place(m_Title, { 24.0f, PanelHeight - 36.0f });
        Place(m_Text, { 24.0f, PanelHeight - 70.0f });
        Place(m_Code, { 24.0f, 20.0f });
        Place(m_Help, { size.X - 420.0f, PanelHeight - 28.0f });

        m_Title.GetComponent<TextComponent>().Text = words.Title;
        m_Text.GetComponent<TextComponent>().Text = words.Text;
        m_Text.GetComponent<TextComponent>().MaxWidth = size.X - 48.0f;
        m_Code.GetComponent<TextComponent>().Text = words.Code;
        m_Help.GetComponent<TextComponent>().Text = m_IsPaused ? PausedHelp : ShowHelp;

        ShowProofs(size);
    }

    void Director::ShowProofs(const Vec2f& windowSize) {
        const Progress all = GetProgressAfterThis();
        std::string lines = std::to_string(all.Yes) + " YES,  " + std::to_string(all.No) + " NO\n";
        size_t count = 1;
        for (size_t i = 0; i < m_Proofs.size(); i++) {
            const Proof& proof = m_Proofs[i];
            if (proof.IsTrue && i + ShownProofs < m_Proofs.size())
                continue;

            lines += (proof.IsTrue ? "[color=#8CF28C]YES[/color]  " : "[color=#FF6666]NO[/color]  ") + proof.Text + "\n";
            count++;
        }

        const float height = count * ProofHeight + 14.0f;
        Stretch(m_ProofsBack, { windowSize.X - ProofsWidth, windowSize.Y - height }, { ProofsWidth, height });
        Place(m_ProofsText, { windowSize.X - ProofsWidth + 16.0f, windowSize.Y - 26.0f });
        m_ProofsText.GetComponent<TextComponent>().Text = lines;
    }

    static std::string GetLabelText(Entity entity) {
        constexpr size_t ShownIDLetters = 4;
        const std::string id = GetIDText(entity);
        std::string text = entity.GetName() + "  " + id.substr(id.size() - ShownIDLetters);
        if (entity.HasComponent<Hits>())
            text += "  " + std::to_string(entity.GetComponent<Hits>().Left) + " of 3";

        return text;
    }

    void Director::ShowLabels(Scene& scene) {
        std::vector<Entity> things;
        for (entt::entity handle : scene.GetView<SpriteRendererComponent>()) {
            Entity entity(handle, &scene);
            const auto& shown = entity.GetComponent<SpriteRendererComponent>();
            if (shown.Sprite.Get() && !shown.Hidden)
                things.push_back(entity);
        }
        if (m_AreLabelsHidden || things.size() > MostLabels)
            things.clear();

        for (auto label = m_Labels.begin(); label != m_Labels.end();) {
            if (std::ranges::find(things, label->first, &Entity::operator entt::entity) != things.end()) {
                ++label;
                continue;
            }

            scene.RemoveEntity(label->second.Back);
            scene.RemoveEntity(label->second.Text);
            label = m_Labels.erase(label);
        }

        for (Entity thing : things) {
            Label& label = m_Labels[thing];
            if (!label.Text) {
                label.Back = scene.CreateEntity("LabelBack");
                label.Back.AddComponent<SpriteRendererComponent>(Dark).SortLayer = LabelLayer;

                label.Text = scene.CreateEntity("Label");
                auto& text = label.Text.AddComponent<TextComponent>("", 0.27f);
                text.Align = TextAlign::Center;
                text.SortLayer = LabelLayer + 1;
            }

            const std::string text = GetLabelText(thing);
            const Vec2f place = GetPlace(thing) + Vec2f(0.0f, thing.GetParent() ? 1.05f : -0.4f);
            Place(label.Text, place);
            label.Text.GetComponent<TextComponent>().Text = text;

            Place(label.Back, place + Vec2f(0.0f, 0.09f));
            label.Back.GetComponent<TransformComponent>().Scale = { text.size() * 0.14f + 0.2f, 0.36f, 1.0f };
        }
    }

    void Director::ShowArrow(Scene& scene) {
        if (!m_Arrow) {
            m_Arrow = scene.CreateEntity("Arrow");
            auto& text = m_Arrow.AddComponent<TextComponent>("V", 0.9f);
            text.Align = TextAlign::Center;
            text.Color = Yellow;
            text.SortLayer = LabelLayer + 2;
        }

        Entity found = m_PointsAt.empty() ? Entity() : FindPersistent(m_PointsAt);
        m_Arrow.GetComponent<TextComponent>().Hidden = !found;
        if (found)
            Place(m_Arrow, GetPlace(found) + Vec2f(0.0f, 1.2f + 0.15f * std::sin(m_StepTime * 6.0f)));
    }

    ProjectSettings GetProject() {
        ProjectSettings project = ProjectSettings::LoadOrExit(THN_PROJECT_FILE);
        project.Scenes = { { Str::Workshop, BuildWorkshop }, { Str::Cave, BuildCave }, { Str::BoilerRoom, BuildBoilerRoom } };
        project.StartScene = Scenes::GetID(Str::Workshop);
        project.StartSave = GetProgress().Step > 0 ? Str::Demo : "";

        return project;
    }
}
