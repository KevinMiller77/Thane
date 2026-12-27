#include <cstdlib>
#include <string>

#include <director.h>
#include <try_it/broken_report.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

static constexpr char ModeSetBy[] = "FULL_SUITE_DEMO";
static constexpr char TryItMode[] = "try";

static bool IsTryItMode() {
    const char* mode = std::getenv(ModeSetBy);
    return mode && mode == std::string(TryItMode);
}

static ProjectSettings GetProjectOfTryIt() {
    ProjectSettings project = Demo::GetProject();
    project.Scenes = Demo::ListTryScenes();
    project.StartScene = Thane::GUID();
    project.StartSave.clear();

    return project;
}

class FullSuiteDemoApp : public Application {
public:
    FullSuiteDemoApp() : Application(IsTryItMode() ? GetProjectOfTryIt() : Demo::GetProject()) {
        if (IsTryItMode())
            Demo::TryIt::Open();
        else
            PushLayer(CreateRef<Demo::Director>());
    }
};

Thane::Application* CreateApplication() {
    Demo::BrokenReport::AllowPictures();
    return new FullSuiteDemoApp();
}
