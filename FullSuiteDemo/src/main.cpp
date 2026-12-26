#include <director.h>

using namespace Thane;

static ApplicationSpecification DemoSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class FullSuiteDemoApp : public Application {
public:
    FullSuiteDemoApp() : Application(Demo::GetProject(), DemoSpec()) {
        PushLayer(CreateRef<Demo::Director>());
    }
};

Thane::Application* CreateApplication() {
    return new FullSuiteDemoApp();
}
