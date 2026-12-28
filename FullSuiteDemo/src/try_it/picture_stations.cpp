#include <try_it/stations.h>

#include <array>
#include <chrono>
#include <cmath>
#include <thread>

#include <try_it/controls.h>
#include <try_it/figure.h>
#include <try_it/scene_parts.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    Str( FigureRoom );
    Str( NotifyRoom );
    Str( FrontRoom  );
    Str( CameraRoom );
    Str( PixelRoom  );
    Str( ShaderRoom );
    Str( WordRoom   );

    Str( Camera     );
    Str( Workshop   );
    Str( Planks     );
    Str( Oil        );
    Str( Ledge      );
    Str( Walls      );

    Str( Barrel     );
    Str( RedPotion  );
    Str( BluePotion );
    Str( Key        );

    Str( Idle       );
    Str( Walk       );
    Str( Use        );
    Str( Swing      );
    Str( Step       );
    Str( Hit        );
    Str( Speed      );

    Str( Strength   );
    Str( Radius     );
    Str( Softness   );
    Str( Color      );
    Str( Amount     );

    Str( Words      );

    static const std::vector<TryDevice> KeysStickMouse = { TryDevice::Keys, TryDevice::Stick, TryDevice::Mouse };
    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static const AssetHandle<ShaderAsset> s_WaveShader("TryWaveShader", "shaders/TryWave");

    static void BuildFigureRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });
        AddFigure(scene, { 0.0f, 0.0f, 0.0f });
    }

    static Text DescribeFigure() {
        const Entity figure = FindIn(Str::FigureRoom, Str::Figure);
        if (!figure || !figure.GetScript<FigureControl>())
            return {};

        const AnimInstance& animator = GetAnimator(figure);
        return Text("State: " + animator.GetStateName() + (animator.IsOverridePlaying() ? ", covered" : "")
            + "     Looks at " + std::to_string((int)animator.GetFacingAngle()) + " degrees     Attacks asked for: "
            + std::to_string(figure.GetScript<FigureControl>()->GetAttacksAsked()) + ", begun: " + std::to_string(figure.GetScript<CountNotifies>()->GetCount(Str::Swing)));
    }

    static void WithAnimator(const std::string& room, const std::function<void(AnimInstance&)>& change) {
        if (const Entity figure = FindIn(room, Str::Figure))
            change(GetAnimator(figure));
    }

    static void BuildFigure(StationPage& page, Panel& area) {
        Scenes::Switch(Str::FigureRoom);
        Column& column = AddLowColumn(area);
        AddWords(column, DescribeFigure, WordSize, WordColor);

        Row& settings = AddControlRow(column);
        AddSliderFor(settings, "Play rate", 0.0f, 4.0f, 1.0f, [](float rate) { WithAnimator(Str::FigureRoom, [&](AnimInstance& animator) { animator.PlayRate = rate; }); });
        AddToggle(settings, "Hurries", false, [](bool isOn) { WithAnimator(Str::FigureRoom, [&](AnimInstance& animator) { animator.SetBool(Str::Hurries, isOn); }); });

        Row& row = AddControlRow(column);
        AddButton(row, "Attack", [] {
            if (const Entity figure = FindIn(Str::FigureRoom, Str::Figure))
                figure.GetScript<FigureControl>()->Attack();
        });
        AddButton(row, "Hurt", [] {
            if (const Entity figure = FindIn(Str::FigureRoom, Str::Figure))
                figure.GetScript<FigureControl>()->GetHurt();
        });
        AddButton(row, "Turn by 45 degrees", [] { WithAnimator(Str::FigureRoom, [](AnimInstance& animator) { animator.SetFacingAngle(std::fmod(animator.GetFacingAngle() + Direction::NorthEast, 360.0f)); }); });
        AddButton(row, "Play Use over it", [] {
            WithAnimator(Str::FigureRoom, [](AnimInstance& animator) { animator.PlayOverride(animator.GetStateMachine().Get()->GetAnimSet()->GetSequence(Str::Use)); });
        });
        AddButton(row, "Idle at once", [] { WithAnimator(Str::FigureRoom, [](AnimInstance& animator) { animator.JumpToState(Str::Idle); }); });
    }

    // Walks in place, and counts for itself how many steps there have to be
    class WalkInPlace : public NativeScript {
    public:
        float GetFramesPlayed() const { return m_FramesPlayed; }

    protected:
        void OnCreate() override {
            AnimInstance& animator = GetAnimator(GetEntity());
            animator.SetFloat(Str::Speed, 1.0f);
            animator.SetFacingAngle(Direction::East);
            animator.JumpToState(Str::Walk);
        }

        void OnUpdate(float ts) override { m_FramesPlayed += ts * GetAnimator(GetEntity()).PlayRate * AnimSequence::UsualFramesPerSecond; }

    private:
        float m_FramesPlayed = 0.0f;
    };

    static void BuildNotifyRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddPicturedFigure(scene, Str::Figure, { 0.0f, 0.0f, 0.0f }).AddComponent<NativeScriptComponent>().Bind<WalkInPlace>().Bind<CountNotifies>();
    }

    static Text DescribeSteps() {
        static constexpr float FramesPerStep = 4.0f;

        const Entity figure = FindIn(Str::NotifyRoom, Str::Figure);
        if (!figure || !figure.GetScript<WalkInPlace>())
            return {};

        const int expected = (int)(figure.GetScript<WalkInPlace>()->GetFramesPlayed() / FramesPerStep) + 1;
        const int heard = figure.GetScript<CountNotifies>()->GetCount(Str::Step);
        return Text("Steps heard: " + std::to_string(heard) + "     Steps there should be: " + std::to_string(expected)
            + (std::abs(heard - expected) > 1 ? "     [color=#FF6666]That doesn't fit[/color]" : "     [color=#8CF28C]That fits[/color]"));
    }

    static void BuildNotifies(StationPage& page, Panel& area) {
        Scenes::Switch(Str::NotifyRoom);
        Column& column = AddLowColumn(area);
        AddWords(column, DescribeSteps, 36.0f, WordColor);

        Row& row = AddControlRow(column);
        for (const float rate : { 1.0f, 0.2f, 5.0f, 30.0f, 0.0f })
            AddButton(row, "Rate " + DescribeNumber(rate), [rate] { WithAnimator(Str::NotifyRoom, [&](AnimInstance& animator) { animator.PlayRate = rate; }); });

        Row& others = AddControlRow(column);
        AddButton(others, "One frame of half a second", [] { std::this_thread::sleep_for(std::chrono::milliseconds(500)); });
        AddButton(others, "Count anew", [] { Scenes::Reload(); });
    }

    // Looks where it goes, for whoever is moved along a path
    class LookAhead : public NativeScript {
    protected:
        void OnCreate() override { m_Before = GetEntity().GetWorldTransform().Translation; }

        void OnUpdate(float ts) override {
            const Vec3f place = GetEntity().GetWorldTransform().Translation;
            const Vec2f way = { place.X - m_Before.X, place.Y - m_Before.Y };
            m_Before = place;

            AnimInstance& animator = GetAnimator(GetEntity());
            animator.SetFloat(Str::Speed, Vec2f::Magnitude(way) > 0.0f ? 1.0f : 0.0f);
            animator.SetFacing(way);
        }

    private:
        Vec3f m_Before;
    };

    static void AddWanderer(Scene& scene, const std::string& name, const Vec3f& middle, const Vec4f& color) {
        const Path round({ middle + Vec3f(-1.6f, 0.0f, 0.0f), middle + Vec3f(0.0f, 0.9f, 0.0f), middle + Vec3f(1.6f, 0.0f, 0.0f), middle + Vec3f(0.0f, -0.7f, 0.0f) }, { .IsCurved = true, .IsClosed = true });
        Entity wanderer = AddPicturedFigure(scene, name, middle, color);
        wanderer.AddComponent<NativeScriptComponent>().Bind<LookAhead>();
        scene.MoveAlong(wanderer, round, { .Speed = 2.0f, .Times = Forever });
    }

    static void BuildFrontRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });
        AddThingAt(scene, "Barrel", Str::Barrel, { -5.0f, 0.2f, 0.0f });
        AddThingAt(scene, "Barrel", Str::Barrel, { -4.0f, 0.5f, 0.0f });
        AddThingAt(scene, "Barrel", Str::Barrel, { 5.0f, 0.3f, 0.0f });
        AddWanderer(scene, "Blue", { -4.5f, 0.3f, 0.0f }, { 0.55f, 0.8f, 1.0f, 1.0f });
        AddWanderer(scene, "Green", { 5.0f, 0.3f, 0.0f }, { 0.6f, 1.0f, 0.6f, 1.0f });

        Entity cart = AddThingAt(scene, "Cart", Str::Barrel, { 1.5f, 1.2f, 0.0f });
        Entity load = AddThingAt(scene, "Load", Str::RedPotion, { 0.0f, 0.7f, 0.0f });
        load.SetParent(cart);
        load.GetComponent<TransformComponent>().Translation = { 0.0f, 0.7f, 0.0f };
        load.GetComponent<SpriteRendererComponent>().SortOffset = -2.0f;
        scene.MoveTo(cart, { 1.5f, -1.4f, 0.0f }, { .Seconds = 3.0f });
        scene.Every(6.0f, [&scene, cart] {
            scene.StartSequence().MoveTo(cart, { 1.5f, 1.2f, 0.0f }, { .Seconds = 3.0f }).MoveTo(cart, { 1.5f, -1.4f, 0.0f }, { .Seconds = 3.0f });
        });

        AddFigure(scene, { 0.0f, 0.0f, 0.0f });
    }

    static void WithPicture(const std::function<void(Entity, SpriteRendererComponent&)>& change) {
        if (const Entity figure = FindIn(Str::FrontRoom, Str::Figure))
            change(figure, figure.GetComponent<SpriteRendererComponent>());
    }

    static void BuildInFront(StationPage& page, Panel& area) {
        Scenes::Switch(Str::FrontRoom);
        Column& column = AddLowColumn(area);

        Row& row = AddControlRow(column);
        AddChoice(row, "Your sort layer", { "0, as all", "1, above", "-1, below" }).OnChange = [](size_t option) {
            static constexpr std::array<int, 3> Layers = { 0, 1, -1 };
            WithPicture([&](Entity, SpriteRendererComponent& picture) { picture.SortLayer = Layers[option]; });
        };
        AddToggle(row, "Sorted by height", true, [](bool isOn) { WithPicture([&](Entity, SpriteRendererComponent& picture) { picture.YSort = isOn; }); });

        Row& others = AddControlRow(column);
        AddToggle(others, "Mirrored", false, [](bool isOn) { WithPicture([&](Entity, SpriteRendererComponent& picture) { picture.FlipX = isOn; }); });
        AddToggle(others, "Upside down", false, [](bool isOn) { WithPicture([&](Entity, SpriteRendererComponent& picture) { picture.FlipY = isOn; }); });
        AddSliderFor(others, "Turned", 0.0f, 6.28f, 0.0f, [](float turned) { WithPicture([&](Entity figure, SpriteRendererComponent&) { figure.GetComponent<TransformComponent>().Rotation.Z = turned; }); });
    }

    static void BuildCameraRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddMaps(scene, Str::Workshop, { Str::Planks, Str::Oil, Str::Ledge, Str::Walls });
        const Entity figure = AddFigure(scene, { 9.0f, 6.0f, 0.0f });
        scene.FindEntity(Str::Camera).AddComponent<CameraFollowComponent2D>(figure).StaysOnMap = true;
    }

    static void WithCamera(const std::string& room, const std::function<void(Entity)>& change) {
        if (const Entity camera = FindIn(room, Str::Camera))
            change(camera);
    }

    static void AddZoom(Widget& parent, const std::string& room, float from, float to) {
        AddSliderFor(parent, "Height of the view", from, to, 11.25f, [room](float height) {
            WithCamera(room, [&](Entity camera) { camera.GetComponent<CameraComponent>().Camera.SetOrthographicSize(height); });
        });
    }

    static void AddRounding(Widget& parent, const std::string& room) {
        AddToggle(parent, "Rounds to pixels", true, [room](bool isOn) { WithCamera(room, [&](Entity camera) { camera.GetComponent<CameraComponent>().RoundsToPixels = isOn; }); });
    }

    static void BuildCamera(StationPage& page, Panel& area) {
        Scenes::Switch(Str::CameraRoom);
        const auto withFollow = [](const std::function<void(CameraFollowComponent2D&)>& change) {
            WithCamera(Str::CameraRoom, [&](Entity camera) { change(camera.GetComponent<CameraFollowComponent2D>()); });
        };

        Column& column = AddLowColumn(area);
        Row& sliders = AddControlRow(column);
        AddZoom(sliders, Str::CameraRoom, 3.0f, 16.0f);
        AddSliderFor(sliders, "Dead zone", 0.0f, 4.0f, 0.0f, [withFollow](float size) { withFollow([&](CameraFollowComponent2D& follow) { follow.DeadZone = { size, size }; }); });
        AddSliderFor(sliders, "Smoothing", 0.0f, 1.0f, 0.0f, [withFollow](float seconds) { withFollow([&](CameraFollowComponent2D& follow) { follow.Smoothing = seconds; }); });

        Row& row = AddControlRow(column);
        AddToggle(row, "Stays on the map", true, [withFollow](bool isOn) { withFollow([&](CameraFollowComponent2D& follow) { follow.StaysOnMap = isOn; }); });
        AddRounding(row, Str::CameraRoom);
        AddButton(row, "Shake", [] { WithCamera(Str::CameraRoom, [](Entity camera) { camera.GetComponent<CameraComponent>().Shake.Start(0.3f, 0.5f); }); });
        AddButton(row, "Shake long", [] { WithCamera(Str::CameraRoom, [](Entity camera) { camera.GetComponent<CameraComponent>().Shake.Start(0.8f, 4.0f, 8.0f); }); });
        AddButton(row, "To the other end", [] {
            if (const Entity figure = FindIn(Str::CameraRoom, Str::Figure)) {
                Vec3f& place = figure.GetComponent<TransformComponent>().Translation;
                place = { place.X < 10.0f ? 17.0f : 3.0f, 6.0f, 0.0f };
            }
        });
    }

    static void BuildPixelRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddMaps(scene, Str::Workshop, { Str::Planks, Str::Oil, Str::Ledge, Str::Walls });
        AddThingAt(scene, Str::Barrel, Str::Barrel, { 9.0f, 6.0f, 0.0f });
        AddThingAt(scene, Str::Key, Str::Key, { 11.0f, 6.0f, 0.0f });
        AddPicturedFigure(scene, Str::Figure, { 10.0f, 6.5f, 0.0f });

        scene.FindEntity(Str::Camera).GetComponent<TransformComponent>().Translation = { 9.0f, 6.0f, 0.0f };
        const Path round({ { 9.0f, 6.0f, 0.0f }, { 10.0f, 6.6f, 0.0f }, { 11.0f, 6.0f, 0.0f }, { 10.0f, 5.4f, 0.0f } }, { .IsCurved = true, .IsClosed = true });
        scene.MoveAlong(scene.FindEntity(Str::Camera), round, { .Speed = 0.4f, .Times = Forever });
    }

    static void SetEnlarged(Enlarged enlarged) {
        for (const char* picture : { Str::Planks, Str::Oil, Str::Ledge, Str::Walls, Str::Barrel, Str::Key })
            AssetManager::Load<TextureAsset>(std::string(picture) + "Texture")->SetEnlarged(enlarged);
    }

    static void BuildPixels(StationPage& page, Panel& area) {
        Scenes::Switch(Str::PixelRoom);
        page.OnLeave = [] { SetEnlarged(Enlarged::Sharp); };

        Row& row = AddControlRow(AddLowColumn(area));
        AddZoom(row, Str::PixelRoom, 0.5f, 16.0f);
        AddRounding(row, Str::PixelRoom);
        AddToggle(row, "Smooth when enlarged", false, [](bool isOn) { SetEnlarged(isOn ? Enlarged::Smooth : Enlarged::Sharp); });
    }

    static const Ref<Material>& GetWave() {
        static const Ref<Material> s_Wave = Material::Create(s_WaveShader.Load());
        return s_Wave;
    }

    struct PostEffects {
        Ref<Material> Vignette = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Vignette)));
        Ref<Material> Tint = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Tint)));
    };

    static void BuildShaderRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });
        GetWave()->Set(Str::Strength, 0.2f);
        GetWave()->Set(Str::Speed, 2.0f);

        for (int i = 0; i < 4; i++)
            AddThingAt(scene, "Waves", i % 2 == 0 ? Str::Barrel : Str::BluePotion, { -6.0f + 4.0f * (float)i, 0.8f, 0.0f }).GetComponent<SpriteRendererComponent>().Material = GetWave();
        AddThingAt(scene, "Still", Str::Barrel, { 8.0f, 0.8f, 0.0f });
        AddFigure(scene, { 0.0f, -1.0f, 0.0f });
    }

    static void BuildShaders(StationPage& page, Panel& area) {
        Scenes::Switch(Str::ShaderRoom);
        const Ref<PostEffects> effects = CreateRef<PostEffects>();
        effects->Vignette->Set(Str::Color, Vec4f(0.0f, 0.0f, 0.0f, 0.9f));
        effects->Vignette->Set(Str::Radius, 0.7f);
        effects->Vignette->Set(Str::Softness, 0.45f);
        effects->Tint->Set(Str::Color, Vec4f(1.0f, 0.55f, 0.3f, 1.0f));
        effects->Tint->Set(Str::Amount, 0.7f);

        Column& column = AddLowColumn(area);
        Row& sliders = AddControlRow(column);
        AddSliderFor(sliders, "How far they swing", 0.0f, 1.0f, 0.2f, [](float strength) { GetWave()->Set(Str::Strength, strength); });
        AddSliderFor(sliders, "How fast", 0.0f, 10.0f, 2.0f, [](float speed) { GetWave()->Set(Str::Speed, speed); });
        AddSliderFor(sliders, "How orange", 0.0f, 1.0f, 0.7f, [effects](float amount) { effects->Tint->Set(Str::Amount, amount); });

        const auto change = [](const Ref<Material>& effect, bool isOn) {
            if (!IsIn(Str::ShaderRoom))
                return;
            if (isOn)
                Scenes::GetCurrent()->AddPostEffect(effect);
            else
                Scenes::GetCurrent()->RemovePostEffect(effect);
        };
        Row& row = AddControlRow(column);
        AddToggle(row, "Dark corners", false, [effects, change](bool isOn) { change(effects->Vignette, isOn); });
        AddToggle(row, "Orange light", false, [effects, change](bool isOn) { change(effects->Tint, isOn); });
    }

    static Entity AddText(Scene& scene, const std::string& words, const Vec3f& place, float size) {
        Entity entity = scene.CreateEntity(Str::Words);
        entity.GetComponent<TransformComponent>().Translation = place;
        TextComponent& text = entity.AddComponent<TextComponent>(words, size);
        text.RichText = true;

        return entity;
    }

    static void BuildWordRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddText(scene, "[color=#FFD959]Colors[/color] and [b]bold words[/b]", { -9.0f, 1.8f, 0.0f }, 0.6f);
        AddText(scene, "Walk with {TryMove}, hit with {TryAttack}, press {UIAccept}", { -9.0f, 0.8f, 0.0f }, 0.5f);
        AddText(scene, "Zoë, Łódź, Ελλάδα, Москва, ½ × ¾ = ⅜", { -9.0f, 0.0f, 0.0f }, 0.5f);
        AddText(scene, "Tiny words that are only readable when you come closer.", { -9.0f, -0.7f, 0.0f }, 0.12f);

        TextComponent& wrapped = AddText(scene, "These words have a width that they must not leave, and stand in the middle of it.", { 2.5f, 1.6f, 0.0f }, 0.45f).GetComponent<TextComponent>();
        wrapped.MaxWidth = 5.5f;
        wrapped.Align = TextAlign::Center;

        const Entity moving = AddText(scene, "Slowly moving words", { -4.0f, -1.6f, 0.0f }, 0.5f);
        scene.MoveAlong(moving, Path({ { -4.0f, -1.6f, 0.0f }, { 4.0f, -1.3f, 0.0f } }), { .Speed = 0.3f, .Times = Forever, .GoesBack = true });
    }

    static Ref<Sprite> MakeFrame(BorderMiddle middle) {
        const Ref<Sprite> frame = Sprite::Create(AssetManager::Load<TextureAsset>(std::string(Str::Barrel) + "Texture"), Recti { 9, 4, 30, 40 });
        frame->SetBorder({ .Left = 8, .Right = 8, .Bottom = 10, .Top = 12, .Middle = middle });

        return frame;
    }

    static void BuildWorldWords(StationPage& page, Panel& area) {
        Scenes::Switch(Str::WordRoom);
        Column& column = AddLowColumn(area);
        Row& frames = AddControlRow(column);
        std::vector<Panel*> boxes;
        for (const auto& [name, middle] : { std::pair { "Stretched", BorderMiddle::Stretch }, std::pair { "Repeated", BorderMiddle::Repeat } }) {
            Panel& box = frames.Add<Panel>();
            box.Back.Sprite = AssetRef<Sprite>(MakeFrame(middle));
            box.Back.PixelSize = 2.0f;
            box.Width = 300.0f;
            box.Height = 110.0f;
            AddWords(box, name, WordSize, WordColor).Place = Place::Center;
            boxes.push_back(&box);
        }

        Row& row = AddControlRow(column);
        AddZoom(row, Str::WordRoom, 1.0f, 20.0f);
        AddSliderFor(row, "Width of the barrels", 100.0f, 700.0f, 300.0f, [boxes](float width) {
            for (Panel* box : boxes)
                box->Width = width;
        });
    }

    std::vector<SceneFunction> ListPictureScenes() {
        return {
            { Str::FigureRoom, BuildFigureRoom },
            { Str::NotifyRoom, BuildNotifyRoom },
            { Str::FrontRoom, BuildFrontRoom },
            { Str::CameraRoom, BuildCameraRoom },
            { Str::PixelRoom, BuildPixelRoom },
            { Str::ShaderRoom, BuildShaderRoom },
            { Str::WordRoom, BuildWordRoom }
        };
    }

    StationPart MakePictureStations() {
        return { "10. Pictures and the camera", {
            { "Figure", "A figure that walks, runs, attacks and is hurt",
              "Walk with W A S D or the right stick, all 8 ways. Attack with J or the right shoulder button, K or the left one hurts. Do it quickly, and while you walk.",
              "The picture fits the way at once. An attack ends before the next begins, so one pressed during it is lost. Hurt begins again each time. Nothing gets stuck.",
              KeysStickMouse, BuildFigure, StationBelow::Scene },
            { "Notifies", "A picture that says when a foot comes down",
              "Change the rate again and again, and press the long frame many times.",
              "The two numbers go up together. They never differ by more than one, whatever you do.",
              KeysAndMouse, BuildNotifies, StationBelow::Scene },
            { "InFront", "Who stands in front",
              "Walk around the barrels and through the two others, W A S D or the right stick. Try each switch meanwhile.",
              "Whoever stands lower is in front, also of the barrel with a bottle on it. The bottle stays on its barrel. Nothing flickers.",
              KeysStickMouse, BuildInFront, StationBelow::Scene },
            { "Camera", "A camera that follows",
              "Walk to all edges and corners at each height of the view, with a dead zone and smoothing. Shake it, and change the size of the window.",
              "With Stays on the map you never see beyond it, unless the view is higher than the map. The pixels of the floor don't shake while you walk.",
              KeysStickMouse, BuildCamera, StationBelow::Scene },
            { "Pixels", "Pixel art at every zoom",
              "Drag the height of the view slowly from end to end while the picture moves. Then the same with the two switches.",
              "All pixels are equally large, and there are no thin lines between the tiles. Smooth is soft when it is close, but has no lines either.",
              KeysAndMouse, BuildPixels, StationBelow::Scene },
            { "Shaders", "A shader of the game, and effects over the picture",
              "Move the sliders, and switch both effects on and off quickly, also together. Make the window larger and smaller.",
              "Only the four at the back swing. The effects change the room but not these words. No frame is black or wrong, and nothing gets blurred.",
              KeysAndMouse, BuildShaders, StationBelow::Scene },
            { "WorldWords", "Words in the world, and pictures with a border",
              "Come close and go away with the view. Use a key, then a gamepad. Make the two barrels narrow and wide.",
              "The letters stay sharp at every size and no tag can be read. The pictures of the keys follow the device. The corners of the two barrels keep their size.",
              KeysAndMouse, BuildWorldWords, StationBelow::Scene }
        } };
    }
}
