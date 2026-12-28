#pragma once

//Will be ifdef WIN32
#include <Core/PlatformInfo.h>
#include <Core/LayerStack.h>
#include <Core/ProjectSettings.h>
#include <Core/Window.h>
#include <Core/ThaneCommon.h>
#include <Core/ThaneInternal.h>
#include <Core/Ref.h>
#include <Core/FramePacer.h>
#include <Dialogue/Talk.h>
#include <Motion/TaskOwner.h>
#include <Utils/Timer.h>
#include <Utils/Logging.h>
#include <ImGui/ImGuiLayer.h>


#include <stdio.h>
#include <optional>
#include <string>
#include <vector>
#include <map>

namespace Thane{
    struct ApplicationSpecification
    {
        bool ImGui = false;

        float FixedStep = 1.0f / 60.0f;
        uint32 MaxFixedSteps = 5;

        std::optional<float> LongestFrame;
    };

    class Application : public TaskOwner
    {
        
    private:
        Timer fps;
        Timer ups;
        float fpsNumber;
        float upsNumber;
        
        float lastFrameTime;

        ApplicationSpecification m_Spec;
        ProjectSettings m_Project;

        float m_RequestSeconds = 0.0f;
        FramePacer m_Pacer;


    protected:
        Ref<Window> window;
        Ref<ImGuiLayer> imGuiLayer;
        bool running = true;
        int m_ExitCode = 0;


        LayerStack EngLayerStack;

        void OnFixedUpdate(float ts);
        bool OnWindowClose(WindowCloseEvent& e);

    public:
        Application(WindowInfo winf, ApplicationSpecification spec = {});
        Application(const std::string& builtInProjectPath, ApplicationSpecification spec = {});
        Application(const ProjectSettings& project, ApplicationSpecification spec = {});
        virtual ~Application();

        inline static Application* Get() { return curEngine; }
        inline Ref<Window> GetWindow() { return window; }
        const ProjectSettings& GetProject() const { return m_Project; }

        void Run();

        //60 times a second
        void OnUpdate(float ts);

        void OnEvent(Event& e);
        void InjectEvent(Event& e);

        void OnImGuiRender();

        virtual void OnAppFixedUpdate(float dt) {};
        virtual void OnAppUpdate(float ts) {};
        virtual void OnAppEvent(Event& e) {};
        virtual void OnAppDraw()  {};
        virtual void OnAppImGui() {};

        float GetUPS() { return upsNumber; }
        float GetFPS() { return fpsNumber; }

        float GetFixedStep() const { return m_Spec.FixedStep; }
        float GetFixedAlpha() const;
        

        void SetFPSAvg(float fps) { fpsNumber = fps; }
        void SetUPSAvg(float ups) { upsNumber = ups; }

        // Ends the run loop after this frame. The app is then deleted
        void RequestExit(int code = 0) { m_ExitCode = code; running = false; }
        int GetExitCode() const { return m_ExitCode; }

        void PushLayer(Ref<Layer> layer);
        void PushOverlay(Ref<Layer> layer);
        void PopLayer(Ref<Layer> layer);
        void PopOverlay(Ref<Layer> layer);

        bool IsRunning() { return running; }

    THANE_INTERNAL:
        static void UpdateScreens(float ts, const Vec2f& windowInRealPixels, float realPixelsPerPoint);

        static ApplicationSpecification ReplaceWrongNumbers(ApplicationSpecification spec);
        static float LimitFrame(float seconds, const ApplicationSpecification& spec);

        void CloseBeforeSystemDoes();

    private:
        static Application* curEngine;

        TimedCalls m_TimedCalls;

        void RunAsOwner(TaskKind kind, const char* call, const std::function<void(TimedCalls& calls, const SequenceOwner& owner)>& start) override;

        void ProcessEvent(Event& e);
        void ReleaseInput();

        void DrawAll();
        void ApplyRequests();
        void ReadChangedFiles();
        void UpdateSavedNames();
        void CloseGame();
    };
}
