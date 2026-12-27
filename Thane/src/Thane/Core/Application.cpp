#include "Application.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <utility>

#include <Actions/Actions.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/TextureAsset.h>
#include <Audio/AudioCore.h>
#include <Core/AppFrame.h>
#include <Core/AppStates.h>
#include <Core/AppSteps.h>
#include <Core/EngineAssets.h>
#include <Core/Input.h>
#include <Core/VFS.h>
#include <Debugging/Autopilot.h>
#include <Debugging/DebugVariables.h>
#include <Debugging/FrameCapture.h>
#include <Debugging/Instrumentor.h>
#include <Dialogue/Dialogues.h>
#include <Graphics/Font.h>
#include <Graphics/Renderer.h>
#include <Motion/Ease.h>
#include <Motion/SequenceTask.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Scenes.h>
#include <Storage/SavedNames.h>
#include <Storage/Saves.h>
#include <Storage/Storage.h>
#include <Tables/Tables.h>
#include <Text/ComputerLanguage.h>
#include <Text/Languages.h>
#include <UI/UIActions.h>
#include <UI/UISounds.h>
#include <Utils/FileIO.h>

namespace Thane {
    static constexpr char s_DefaultIconPath[] = "icons/thane_512x512_rounded.png";

#if defined(_WIN32)
    static constexpr wchar_t s_AppDataVariable[] = L"APPDATA";
#else
    static constexpr char s_HomeVariable[]       = "HOME";
    static constexpr char s_ApplicationSupport[] = "Library/Application Support";
#endif

    Str( Saves );

    Application* Application::curEngine = nullptr;


    Application::Application(WindowInfo winf, ApplicationSpecification spec)
        : m_Spec(ReplaceWrongNumbers(spec))
    {
		THN_PROFILE_FUNCTION();

#if 0
        freopen("tmpout.txt", "w", stdout);
#endif
        LOG_INF("[Application] Making engine instance\n");
        if (curEngine != nullptr)
        {
            LOG_ERR("[Application] Engine already exists!!\n");
        }
        curEngine = this;
        winf.EventCallback = THN_BIND_EVENT_FN(Application::OnEvent);

        // Before the window, which needs to know whether frames will be read back
        FrameCapture::Init();

        // The window can lose focus while it is made
        Input::Init();

        window = Window::Create(winf);
        window->DisableConsole();

        std::vector<uint8_t> icon;
        if (LoadFile(std::filesystem::u8path(EngineAssets::Path(s_DefaultIconPath)), icon))
            window->SetIcon(icon);

        VFS::Init();

        AssetTypes::RegisterEngineTypes();
        ComponentTypes::RegisterEngineTypes();

        Audio::Init();

        Renderer::Init(window->GetContext());

        if (m_Spec.ImGui)
        {
            imGuiLayer = ImGuiLayer::Create();
            PushOverlay(imGuiLayer);
        }

        // After ImGui, so its recorder is the top overlay and sees every event first
        Autopilot::Init();
        
        //Frame and update counters
        fps.Start();
        ups.Start();
        lastFrameTime = 0.0f;
    }

    // Where the system keeps what apps store for the person who is logged in. Empty if it doesn't say
    static std::filesystem::path GetAppDataFolder() {
#if defined(_WIN32)
        const wchar_t* folder = _wgetenv(s_AppDataVariable);
        return folder ? std::filesystem::path(folder) : std::filesystem::path();
#else
        const char* home = std::getenv(s_HomeVariable);
        return home ? std::filesystem::path(home) / s_ApplicationSupport : std::filesystem::path();
#endif
    }

    static std::filesystem::path FindSavesFolder(const ProjectSettings& project) {
        if (const char* folder = std::getenv(DebugVariables::Saves))
            return std::filesystem::u8path(folder);

        const std::string& name = project.PlayerFolder.empty() ? project.Name : project.PlayerFolder;
        std::filesystem::path appData = GetAppDataFolder();
        if (!appData.empty() && IsPortableFileName(name))
            return appData / std::filesystem::u8path(name) / Str::Saves;

        return {};
    }

    Application::Application(const std::string& builtInProjectPath, ApplicationSpecification spec)
        : Application(ProjectSettings::LoadOrExit(builtInProjectPath), spec) {}

    Application::Application(const ProjectSettings& project, ApplicationSpecification spec)
        : Application(WindowInfo(project.Name.c_str(), project.WindowSize.X, project.WindowSize.Y), spec)
    {
        m_Project = project;
        CollisionTags::Use(project.Collision);
        ShapeGrid2D::UseCellSize(project.CollisionCellSize);
        InputSettings::Use(project.Input);
        UISettings::Use(project.UI);
        Languages::Use(project.Languages, GetComputerLanguages());
        Font::UseFallbacks(project.FallbackFonts);
        Font::UseSettings(project.FontAtlasSize, project.FontSharpness);

        AssetManager::Open(project.Folder, project.RawFolder, project.AssetFolder);
#ifndef THN_DEBUG
        AssetManager::KeepShippedFiles();
#endif
        Actions::AddKnownNames(UIActions::FindSet());
        Actions::Use(project.ActionSets);
        Scenes::Use(project.Scenes, project.StartScene);
        Saves::Use(FindSavesFolder(project));

        if (project.Icon.IsValid())
            window->SetIcon(AssetManager::Load<TextureAsset>(project.Icon)->GetFile());
    }

    Application::~Application()
    {
		THN_PROFILE_FUNCTION();
        CloseGame();
        imGuiLayer = nullptr;
        AppSteps::Reset();
        Actions::Reset();
        Font::UseFallbacks({});
        UISettings::Use({});
        UISounds::Stop();

        Audio::Shutdown();
        Renderer::Shutdown();

        curEngine = nullptr;
    }

    bool Application::OnWindowClose(WindowCloseEvent& e)
    {
        running = false;
        return true;
    }

    void Application::OnImGuiRender()
    {
		THN_PROFILE_FUNCTION();
        imGuiLayer->Begin();

        OnAppImGui();
        EngLayerStack.RunImGuiRender();
        AppStates::OnImGuiRender();
        imGuiLayer->End();
    }

    void Application::OnFixedUpdate(float ts)
    {
        THN_PROFILE_FUNCTION();

        m_TimedCalls.StartFrame();
        EngLayerStack.StartFrame();

        AppSteps::Run(ts, m_Spec.FixedStep, m_Spec.MaxFixedSteps, [this](float dt)
        {
            EngLayerStack.RunFixedUpdate(dt);
            OnAppFixedUpdate(dt);
        });
    }

    // Until the app closes, and also until the script that gives a function is gone
    void Application::RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start)
    {
        start(m_TimedCalls, SequenceOwner { .OfTalks = { .Object = this } });
    }

    float Application::GetFixedAlpha() const
    {
        return AppSteps::GetAlpha();
    }

    void Application::OnUpdate(float ts)
    {
        THN_PROFILE_FUNCTION();

        uint32 newUpdate = ups.FrameKeep();
        Scenes::OnUpdate(ts);
        AppStates::OnUpdate(ts);

        {
            THN_PROFILE_SCOPE("Layer updates");
            EngLayerStack.RunUpdate(ts);
        }

        {
            THN_PROFILE_SCOPE("On Game Update");
            m_TimedCalls.Update(ts, ts);
            OnAppUpdate(ts);
        }

        Dialogues::Update(ts);

    }

    void Application::OnEvent(Event& e)
    {
        if (Input::IsScripted() && e.IsInCategory(EventCategoryInput))
        {
            return;
        }

        ProcessEvent(e);
        Input::Update(e);

        if (e.GetEventType() == EventType::WindowLostFocus)
            ReleaseInput();
        if (e.GetEventType() == EventType::WindowFocus)
            ReadChangedFiles();
    }

    // The next frame is as long as without it, as with a request
    void Application::ReadChangedFiles()
    {
        Timer spent;
        AssetManager::ReadChangedFiles();
        m_RequestSeconds += (float)spent.GetTimePassed();
    }

    // Another window gets the real releases
    void Application::ReleaseInput()
    {
        std::set<KeyCode> keys = Input::GetHeldKeys();
        for (KeyCode key : keys)
        {
            KeyReleasedEvent released((int)key);
            OnEvent(released);
        }

        std::set<MouseCode> buttons = Input::GetHeldMouseButtons();
        for (MouseCode button : buttons)
        {
            MouseButtonReleasedEvent released(button);
            OnEvent(released);
        }
    }

    void Application::InjectEvent(Event& e)
    {
        ProcessEvent(e);
    }

    void Application::ProcessEvent(Event& e)
    {
        OnAppEvent(e);

        EventDispatcher dispatch(e);
        dispatch.Dispatch<WindowCloseEvent>(THN_BIND_EVENT_FN(Application::OnWindowClose));

        EngLayerStack.HearPlatformEvent(e);
        AppStates::OnEvent(e);
        Actions::OnEvent(e);
    }

    void Application::PushLayer(Ref<Layer> layer)
    {
        EngLayerStack.PushLayer(layer);
    }

    void Application::PushOverlay(Ref<Layer> layer)
    {
        EngLayerStack.PushOverlay(layer);
    }

    void Application::PopLayer(Ref<Layer> layer)
    {
        EngLayerStack.PopLayer(layer);
    }

    void Application::PopOverlay(Ref<Layer> layer)
    {
        EngLayerStack.PopOverlay(layer);
    }

    std::deque<float> frameTimes;

    // Frames over total time; averaging 1/ts lets one short frame dominate
    float FPSTick(float ts)
    {
        if (frameTimes.size() == 60)
        {
            frameTimes.pop_front();
        }
        frameTimes.push_back(ts);

        float total = 0.0f;
        for (float t : frameTimes)
        {
            total += t;
        }

        return total > 0.0f ? frameTimes.size() / total : 0.0f;
    }

    // After everything that can change a value. All are asked before the first is laid out, because a function may add a screen elsewhere
    void Application::UpdateScreens(float ts, const Vec2f& windowInRealPixels, float realPixelsPerPoint)
    {
        THN_PROFILE_FUNCTION();
        AppStates::PointAtScreens();
        Scenes::UpdateScreens(ts);
        AppStates::UpdateScreens(ts);

        Scenes::LayOutScreens(windowInRealPixels);
        AppStates::LayOutScreens(windowInRealPixels, realPixelsPerPoint);
    }

    void Application::DrawAll()
    {
        if (AppStates::HidesScene())
        {
            RendererConfig::BeginMainPass(true, { 0.0f, 0.0f, 0.0f, 1.0f });
            RendererConfig::EndMainPass();
        }
        else
        {
            Scenes::Draw();
        }

        AppStates::Draw();
        Scenes::DrawTransition();
    }

    // Loading and saving take time that scripts and physics shouldn't see, or everything jumps in the new scene
    void Application::ApplyRequests()
    {
        Timer spent;
        Saves::ApplyRequests();
        Scenes::ApplySwitch();
        AppStates::ApplyChanges();
        m_RequestSeconds = (float)spent.GetTimePassed();
    }

    // With these no step would ever run, or no time would go by
    ApplicationSpecification Application::ReplaceWrongNumbers(ApplicationSpecification spec)
    {
        const ApplicationSpecification usual;
        if (!std::isfinite(spec.FixedStep) || spec.FixedStep <= 0.0f)
        {
            LOG_ERR("[Application] FixedStep is %.3f, so physics and OnFixedUpdate would never run. It has to be above 0, so it is %.4f\n", spec.FixedStep, usual.FixedStep);
            spec.FixedStep = usual.FixedStep;
        }

        if (spec.MaxFixedSteps == 0)
        {
            LOG_ERR("[Application] MaxFixedSteps is 0, so physics and OnFixedUpdate would never run. It has to be above 0, so it is %u\n", usual.MaxFixedSteps);
            spec.MaxFixedSteps = usual.MaxFixedSteps;
        }

        if (spec.LongestFrame && !(*spec.LongestFrame > 0.0f))
        {
            LOG_ERR("[Application] LongestFrame is %.3f, and no time would ever go by. It has to be above 0, so the usual one is used\n", *spec.LongestFrame);
            spec.LongestFrame.reset();
        }

        return spec;
    }

    // While somebody holds the window, or the computer sleeps, no frame runs. The rest is dropped for everybody alike, usually what physics would drop anyway
    float Application::LimitFrame(float seconds, const ApplicationSpecification& spec)
    {
        const ApplicationSpecification usual;
        const float ofPhysics = spec.FixedStep * spec.MaxFixedSteps;
        const float longest = ofPhysics > 0.0f ? ofPhysics : usual.FixedStep * usual.MaxFixedSteps;

        return std::clamp(seconds, 0.0f, spec.LongestFrame.value_or(longest));
    }

    // Only the game dev's own runs, because the file is part of the project
    void Application::UpdateSavedNames()
    {
#ifdef THN_DEBUG
        if (!m_Project.Folder.empty())
            SavedNames::UpdateFile(m_Project.Folder / SavedNames::FileName);
#endif
    }

    // Layers and states can still ask for a save while they close
    void Application::CloseGame()
    {
        EngLayerStack.Clear();
        AppStates::Shutdown();
        Saves::Shutdown();
        Scenes::Shutdown();
        Storage::Shutdown();
        m_TimedCalls.StopAll();
        Tables::Forget();
        Dialogues::Shutdown();
        Ease::ForgetFunctions();
    }

    // The system ends the program right after this, and Run never gets to its end. The game hears the same as when its window is closed
    void Application::CloseBeforeSystemDoes()
    {
        if (running)
        {
            WindowCloseEvent event;
            OnEvent(event);
        }

        CloseGame();
    }

    void Application::Run()
    {
        THN_PROFILE_FUNCTION();
        Saves::Start(m_Project.StartSave);
        Scenes::Start();
        AppStates::ApplyChanges();

        while (running)
        {
            {
                THN_PROFILE_SCOPE("RunLoop");
                float ts = window->GetTime();
                const AppFrame frame;

                float avg = FPSTick(ts);
                fpsNumber = avg;
                upsNumber = avg;

                ts = LimitFrame(ts - std::exchange(m_RequestSeconds, 0.0f), m_Spec);

                const bool isShown = !window->IsMinimized();
                Actions::SetMinimized(!isShown);
                if (isShown)
                {
                    Actions::Update(ts);
                    ts = m_Pacer.Next(ts, window->GetRefreshInterval(), window->IsVSync());

                    {
                        THN_PROFILE_SCOPE("Update");
                        Renderer2D::BeginFrame();
                        Renderer::AddAppTime(ts);
                        OnFixedUpdate(ts);
                        OnUpdate(ts);
                        const Vec2u windowInRealPixels = window->GetSizeInRealPixels();
                        UpdateScreens(ts, { (float)windowInRealPixels.X, (float)windowInRealPixels.Y }, window->GetRealPixelsPerPoint());
                        DrawAll();
                    }
                    if (imGuiLayer)
                    {
                        THN_PROFILE_SCOPE("ImGui Render");
                        OnImGuiRender();
                    }
                    else
                    {
                        // ImGui's End presents the frame when ImGui is on
                        RendererConfig::BeginMainPass(false, {});
                        RendererConfig::Commit();
                    }
                }

                frame.StartNext();
                if (isShown)
                {
                    if (running)
                        ApplyRequests();

                    UpdateSavedNames();
                }

                {
                    THN_PROFILE_SCOPE("Window update");
                    window->OnUpdate();
                }
            }
        }

        // While the app is still whole, because layers and scripts may use it
        CloseGame();
    }
}
