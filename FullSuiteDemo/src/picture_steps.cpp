#include <director.h>
#include <picture.h>
#include <show_things.h>

#include <algorithm>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Pictures[] = "18. The camera and pictures";
    }

    Str( ShowPictures );

    Str( Walker   );
    Str( Easel    );
    Str( RedBox   );
    Str( BlueBox  );
    Str( Flag     );
    Str( Words    );

    Str( Speed    );
    Str( Strength );
    Str( Color    );
    Str( Amount   );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 4.0f;
    static constexpr float DrawSeconds = 0.2f;

    static constexpr float MapWidth = 20.0f;
    static constexpr float FreeWay = 2.0f;
    static constexpr float ShakeStrength = 0.5f;

    static const Vec2f WhereTheyCross = { 35.5f, 0.5f };

    static Entity GetCamera() {
        return Scenes::GetCurrent()->GetMainCamera();
    }

    static CameraFollowComponent2D& GetFollow() {
        return GetCamera().GetComponent<CameraFollowComponent2D>();
    }

    static float GetCameraX() {
        return GetPlace(GetCamera()).X;
    }

    static float GetWalkerX() {
        return GetPlace(FindByName(Str::Walker)).X;
    }

    static void Send(const Vec2f& velocity) {
        SetVelocity(Str::Walker, velocity);
        GetAnimator(Str::Walker).SetFacing(velocity);
        GetAnimator(Str::Walker).SetFloat(Str::Speed, Vec2f::Magnitude(velocity));
    }

    static Vec2f GetViewSize() {
        const Vec2f window = Scenes::GetCurrent()->GetViewportSize();
        const float height = GetCamera().GetComponent<CameraComponent>().Camera.GetOrthographicSize();
        return { height * window.X / window.Y, height };
    }

    static const Ref<Material>& GetWave() {
        static const AssetHandle<ShaderAsset> s_Shader("TryWaveShader", "shaders/TryWave");
        static const Ref<Material> s_Wave = Material::Create(s_Shader.Load());
        return s_Wave;
    }

    void Director::WritePictures() {
        OpenScene({ Titles::Pictures, "A camera on a map, and who is seen in front of whom.", "scenes/Show/ShowPictures.thicket" }, Str::ShowPictures);
        WriteCamera();
        WriteOrder();
        WriteShaders();
    }

    void Director::WriteCamera() {
        const Words follow = { Titles::Pictures, "The camera goes along with whoever walks.", "camera.AddComponent<CameraFollowComponent2D>( walker );" };
        Do(follow, 0.0f, [] {
            GetFollow().Target = FindByName(Str::Walker);
            GetFollow().JumpToTarget();
            Send({ 3.0f, 0.0f });
        });
        WaitFor(follow, MostSeconds, [] { return GetWalkerX() > 10.0f; });
        Do(follow, 0.0f, [] { Send({}); });
        Watch(follow, 0.2f);
        Check(follow, ReadSeconds, "The camera went along", [] { return GetCameraX() > 10.0f && IsNear(GetPlace(GetCamera()), GetPlace(FindByName(Str::Walker))); });

        const Ref<float> before = CreateRef<float>(0.0f);
        const Words zone = { Titles::Pictures, "Now they may walk 2 to each side of the middle before it moves.", "follow.DeadZone = { 2, 0 };" };
        Do(zone, 0.0f, [before] {
            GetFollow().DeadZone = { FreeWay, 0.0f };
            *before = GetCameraX();
            Send({ 3.0f, 0.0f });
        });
        WaitFor(zone, MostSeconds, [before] { return GetWalkerX() > *before + 1.5f; });
        Check(zone, 0.0f, "It rests while they are near the middle", [before] { return GetWalkerX() > *before + 1.5f && IsNear(GetCameraX(), *before, 0.0f); });
        WaitFor(zone, MostSeconds, [before] { return GetWalkerX() > *before + 4.0f; });
        Do(zone, 0.0f, [] { Send({}); });
        Watch(zone, 0.2f);
        Check(zone, ReadSeconds, "Then it keeps 2 behind them", [] { return IsNear(GetWalkerX() - GetCameraX(), FreeWay); });

        const Words edge = { Titles::Pictures, "They walk into the corner of the map. The camera stops where the map ends.", "follow.StaysOnMap = true;" };
        Do(edge, 0.0f, [] {
            GetFollow().DeadZone = {};
            Send({ 3.0f, -3.0f });
        });
        WaitFor(edge, MostSeconds, [] { return GetWalkerX() > 18.5f; });
        Do(edge, 0.0f, [] { Send({}); });
        Watch(edge, 0.2f);
        Check(edge, ReadSeconds, "Nothing outside the map is seen", [] {
            const Vec2f half = GetViewSize() * 0.5f;
            return GetWalkerX() > 18.0f && IsNear(GetPlace(GetCamera()), { MapWidth - half.X, half.Y });
        });

        const Ref<float> widest = CreateRef<float>(0.0f);
        const Words shake = { Titles::Pictures, "It shakes for half a second, weaker and weaker.", "camera.Shake.Start( 0.5f, 0.5f );" };
        Do(shake, 0.0f, [] { GetCamera().GetComponent<CameraComponent>().Shake.Start(ShakeStrength, 0.5f); });
        WaitFor(shake, 0.4f, [widest] {
            const Vec2f offset = GetCamera().GetComponent<CameraComponent>().Shake.GetOffset();
            *widest = std::max({ *widest, std::abs(offset.X), std::abs(offset.Y) });
            return false;
        });
        Check(shake, 0.0f, "It shakes, but not wider than asked", [widest] { return *widest > 0.1f && *widest <= ShakeStrength; });
        Watch(shake, 0.4f);
        Check(shake, ReadSeconds, "And is still again", [] { return Vec2f::Magnitude(GetCamera().GetComponent<CameraComponent>().Shake.GetOffset()) == 0.0f; });
    }

    void Director::WriteOrder() {
        const Ref<Picture> picture = CreateRef<Picture>();
        const auto draw = [this, picture](const Words& words) {
            Watch(words, DrawSeconds);
            Do(words, 0.0f, [picture] { picture->DrawScene(); });
            Watch(words, DrawSeconds);
        };

        const Words front = { Titles::Pictures, "Two boxes cross. Whoever stands lower is in front: the blue one.", "sprite.YSort = true;" };
        Do(front, 0.0f, [] {
            GetFollow().Target = FindByName(Str::Easel);
            GetFollow().StaysOnMap = false;
            GetFollow().JumpToTarget();
            GetCamera().GetComponent<CameraComponent>().Camera.SetOrthographicSize(11.25f);
        });
        draw(front);
        Check(front, ReadSeconds, "The lower one is in front", [picture] { return picture->IsSeenAt(Str::BlueBox, WhereTheyCross); });

        const Words swap = { Titles::Pictures, "The red one steps down, so now it covers the blue one.", "" };
        Do(swap, 0.0f, [] { Place(FindByName(Str::RedBox), { 35.0f, -0.5f }); });
        draw(swap);
        Check(swap, ReadSeconds, "Also after they moved", [picture] { return picture->IsSeenAt(Str::RedBox, { 35.5f, 0.0f }); });

        const Words layer = { Titles::Pictures, "The blue one gets a higher layer. That counts more than where they stand.", "sprite.SortLayer = 1;" };
        Do(layer, 0.0f, [] { FindByName(Str::BlueBox).GetComponent<SpriteRendererComponent>().SortLayer = 1; });
        draw(layer);
        Check(layer, ReadSeconds, "A higher layer is always in front", [picture] { return picture->IsSeenAt(Str::BlueBox, { 35.5f, 0.0f }); });

        const Words text = { Titles::Pictures, "The words above are a thing of the scene, like the boxes.", "entity.AddComponent<TextComponent>( \"Words in the world\", 0.9f );" };
        const auto countLetters = [picture] { return picture->CountSeen(Str::Words, { 34.0f, 2.0f }, { 42.0f, 4.0f }); };
        draw(text);
        Check(text, ReadSeconds, "The words are seen", [countLetters] { return countLetters() > 200; });

        const Words empty = { Titles::Pictures, "Now they say nothing.", "text.Text = \"\";" };
        Do(empty, 0.0f, [] { FindByName(Str::Words).GetComponent<TextComponent>().Text = ""; });
        draw(empty);
        Check(empty, ReadSeconds, "And gone when they are empty", [countLetters] { return countLetters() == 0; });
    }

    void Director::WriteShaders() {
        static constexpr float Lean = 1.0f;
        static const Vec2f BesideTheTop = { 42.9f, 1.4f };

        const Ref<Picture> picture = CreateRef<Picture>();
        const auto set = [](float strength, float speed) {
            FindByName(Str::Flag).GetComponent<SpriteRendererComponent>().Material = GetWave();
            GetWave()->Set(Str::Strength, strength);
            GetWave()->Set(Str::Speed, speed);
        };
        const auto draw = [this, picture](const Words& words) {
            Watch(words, DrawSeconds);
            Do(words, 0.0f, [picture] { picture->DrawScene(); });
            Watch(words, DrawSeconds);
        };

        const Words straight = { Titles::Pictures, "The green box has a shader of this game. At strength 0 it stands straight.", "material->Set( \"Strength\", 0.0f );" };
        Do(straight, 0.0f, [set] { set(0.0f, 0.0f); });
        draw(straight);
        Check(straight, ReadSeconds, "Strength 0 leaves the box alone", [picture] { return picture->IsSeenAt(Str::Flag, { 42.4f, 1.4f }) && !picture->IsSeenAt(Str::Flag, BesideTheTop); });

        const Words leans = { Titles::Pictures, "At strength 1 its top has to be one further to the right.", "material->Set( \"Strength\", 1.0f );" };
        Do(leans, 0.0f, [set] { set(Lean, 0.0f); });
        draw(leans);
        Check(leans, ReadSeconds, "The shader gets the new value", [picture] { return GetWave()->Get<float>(Str::Strength) == Lean && picture->IsSeenAt(Str::Flag, BesideTheTop); });
        Do(leans, 0.0f, [set] { set(0.3f, 3.0f); });

        const Vec4f plain = { 0.8f, 0.6f, 0.4f, 1.0f };
        const Vec4f tint = { 0.5f, 1.0f, 0.25f, 1.0f };
        const Ref<Ref<Material>> effect = CreateRef<Ref<Material>>();
        const Ref<Ref<TintedPicture>> tinted = CreateRef<Ref<TintedPicture>>();
        const auto isColor = [tinted](const Vec4f& wanted) {
            const Vec4f color = (*tinted)->ReadColor();
            return IsNear(color.X, wanted.X, 0.01f) && IsNear(color.Y, wanted.Y, 0.01f) && IsNear(color.Z, wanted.Z, 0.01f);
        };

        const auto checkColor = [this](const Words& words, const std::string& proof, const std::function<bool()>& isTrue) {
            if (TintedPicture::CanReadColor())
                Check(words, ReadSeconds, proof, isTrue);
            else
                Say(words, ReadSeconds);
        };

        const Words on = { Titles::Pictures, "An effect lies over the whole picture and makes it green.", "scene.AddPostEffect( tint );" };
        Do(on, 0.0f, [plain, tint, effect, tinted] {
            *effect = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Tint)));
            (*effect)->Set(Str::Color, tint);
            (*effect)->Set(Str::Amount, 1.0f);
            Scenes::GetCurrent()->AddPostEffect(*effect);

            *tinted = CreateRef<TintedPicture>(plain, *effect);
            (*tinted)->Draw(true);
        });
        Watch(on, DrawSeconds);
        checkColor(on, "The effect changes the colors", [isColor, plain, tint] { return isColor(plain * tint); });

        const Words off = { Titles::Pictures, "Off again, and the colors are as before.", "scene.RemovePostEffect( tint );" };
        Do(off, 0.0f, [effect, tinted] {
            Scenes::GetCurrent()->RemovePostEffect(*effect);
            (*tinted)->Draw(false);
        });
        Watch(off, DrawSeconds);
        checkColor(off, "Without it they are as before", [isColor, plain] { return isColor(plain); });
    }
}
