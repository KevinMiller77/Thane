#include <art.h>
#include <chest.h>
#include <exit.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <pause.h>
#include <player.h>
#include <title.h>

using namespace Thane;

Str( Player );
Str( Camera );

Str( SwayMaterial );
Str( Time         );

static void SaveGame() {
    Saves::Write(Application::Get()->GetProject().StartSave);
}

// The new game would stand still if it was started from the pause
static void StartOver() {
    if (Scenes::StartOver())
        AppStates::Use({});
}

class GameLayer : public Layer, public EventListener<SceneEntered>, public TriggeredListener<Str::Pause> {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        m_Sway = AssetManager::Load<Material>(Str::SwayMaterial);
    }

    void OnDetach() override {
        SaveGame();
    }

    void OnEvent(const SceneEntered& entered) override {
        Entity player = entered.Scene.FindPersistent(Str::Player);
        if (!player)
            player = entered.Scene.CreateEntity<Player::EPlayer>(Str::Player);

        entered.Scene.CreateEntity<FollowCamera::ECamera>(Str::Camera, player);

        SaveGame();
    }

    void OnEvent(const Triggered<Str::Pause>& action) override {
        AppStates::Push(CreateRef<Pause::Paused>());
    }

    void OnUpdate(float ts) override {
        if (Scenes::IsPaused())
            return;

        m_Time += ts;
        m_Sway->Set(Str::Time, m_Time);
    }

    void OnPlatformEvent(Event& event) override {
        EventDispatcher(event).Dispatch<KeyPressedEvent>([](KeyPressedEvent& key) {
            if (key.GetKeyCode() == (int)KeyCode::F1 && key.GetRepeatCount() == 0)
                ShapeOutlines::SetEnabled(!ShapeOutlines::IsEnabled());

            if (key.GetKeyCode() == (int)KeyCode::F5 && key.GetRepeatCount() == 0)
                StartOver();

            return false;
        });
    }

private:
    Ref<Material> m_Sway;
    float m_Time = 0.0f;
};

static ApplicationSpecification GameSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class FourWildsApp : public Application {
public:
    FourWildsApp() : Application(THN_PROJECT_FILE, GameSpec()) {
        RegisterTypes<Title::Fade>();
        RegisterTypes<Chest::Lid, Exit::Goal, Exit::Leave>();
        RegisterTypes<Player::EPlayer, Player::MovementInfo, Player::Movement, Player::Animation, Player::Footsteps, Player::Attack, Player::Hands>();

        Scenes::SetTransition(CreateRef<FadeTransition>());

        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
