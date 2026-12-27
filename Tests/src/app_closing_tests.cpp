#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <cstdlib>
#include <filesystem>

#include <Thane.h>
#include <Debugging/DebugVariables.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Last );

    class SavesAtTheEnd : public Layer {
    public:
        void OnDetach() override {
            Detached++;
            Saves::Write(Str::Last);
        }

        int Detached = 0;
    };

    class HiddenApp : public Application {
    public:
        HiddenApp() : Application(WindowInfo("Hidden", 320, 180)) {}

        void OnAppEvent(Event& event) override {
            if (event.GetEventType() == EventType::WindowClose)
                Closes++;
        }

        int Closes = 0;
    };
}

TEST_SUITE("App closing") {
    TEST_CASE("When the system ends the program, the game is closed and saved once") {
        if (!MetalRendererAPI::GetDevice())
            return;

        setenv(DebugVariables::Background, "1", 1);
        TempFolder folder;
        const Ref<SavesAtTheEnd> layer = CreateRef<SavesAtTheEnd>();
        {
            HiddenApp app;
            Saves::Use(folder.Path());
            app.PushLayer(layer);

            app.CloseBeforeSystemDoes();
            CHECK_FALSE(app.IsRunning());
            CHECK(app.Closes == 1);
            CHECK(layer->Detached == 1);
            CHECK_FALSE(std::filesystem::is_empty(folder.Path()));

            for (const auto& file : std::filesystem::directory_iterator(folder.Path()))
                std::filesystem::remove_all(file.path());
            app.CloseBeforeSystemDoes();
            CHECK(app.Closes == 1);
        }

        CHECK(layer->Detached == 1);
        CHECK(std::filesystem::is_empty(folder.Path()));
    }
}

#endif
