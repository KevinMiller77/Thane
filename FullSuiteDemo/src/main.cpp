#include <director.h>

using namespace Thane;

class FullSuiteDemoApp : public Application {
public:
    FullSuiteDemoApp() : Application(Demo::GetProject()) {
        PushLayer(CreateRef<Demo::Director>());
    }
};

Thane::Application* CreateApplication() {
    return new FullSuiteDemoApp();
}
