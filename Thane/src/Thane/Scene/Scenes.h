#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Scene/Entity.h>
#include <Scene/SceneEntry.h>
#include <Scene/SceneEvents.h>
#include <Scene/SceneFunction.h>
#include <Scene/SceneTransition.h>
#include <Utils/GUID.h>

namespace Thane {
    class StorageSnapshot;
    struct SceneSource;
    struct WantedSwitch;

    struct SwitchOptions {
        std::string EntryPoint;
        Variables Values;
        Ref<SceneTransition> Transition;
        bool NewPlaythrough = false;
    };

    class Scenes {
    public:
        static void Use(const std::vector<SceneFunction>& functions, const GUID& startScene);
        static GUID GetID(const std::string& name);
        static bool Exists(const std::string& name);

        static void SetTransition(const Ref<SceneTransition>& transition);
        static bool Switch(const std::string& name, const SwitchOptions& options = {});
        static bool StartOver(const Ref<SceneTransition>& transition = nullptr);
        static bool Reload(const Ref<SceneTransition>& transition = nullptr);
        static bool SwitchToSnapshot(const StorageSnapshot& snapshot, const Ref<SceneTransition>& transition = nullptr);
        static bool IsSwitching();

        static Scene* GetCurrent();
        static const std::string& GetCurrentName();

        static const SceneEntry& GetEntry();
        static Entity GetEntryPoint();
        static void SetPlacesArrivals(bool placesArrivals);

        static bool IsPaused();

    THANE_INTERNAL:
        static void Start();
        static void AddFrame(float ts, float step, uint32 maxSteps);
        static bool RunNextStep();
        static void OnUpdate(float ts);

        static void UpdateScreens(float ts);
        static void LayOutScreens(const Vec2f& windowInRealPixels);
        static void Draw();
        static void DrawTransition();
        static bool IsTransitionBlocking();

        static void ApplySwitch();
        static void Shutdown();

        static void SetPaused(bool isPaused);
        static void StoreCurrent();
        static void StoreKnown();
        static bool IsEnteringScene();

        static bool ReloadWithSnapshot(const StorageSnapshot& snapshot, const Ref<SceneTransition>& transition);
        static bool IsWaitingForSnapshot();
        static bool CanLoad(const std::string& name);

    private:
        static void EnterWithoutTransition(const WantedSwitch& wanted, const SceneSource& source);
        static void EnterScene(const SceneSource& source, const SceneEntry& entry, const std::optional<StorageSnapshot>& snapshot);
    };
}
