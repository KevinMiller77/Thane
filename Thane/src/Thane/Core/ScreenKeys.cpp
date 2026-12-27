#include "ScreenKeys.h"

#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <Actions/Actions.h>
#include <Events/Events.h>
#include <Events/Listener.h>
#include <UI/Screen.h>
#include <UI/UIActions.h>

#include "AppStates.h"

namespace Thane {
    struct FocusedScreen {
        Ref<Screen> Active;
        const AppState* Owner = nullptr;
    };

    struct ScreenKeysState {
        std::optional<const AppState*> Owner;
        Ref<ActionSet> Set;
        Listener Actions;
    };

    static ScreenKeysState s_ScreenKeys;

    static bool TakesKeys(const Screen& screen) { return screen.TakesFocus && screen.IsOpen() && screen.IsShown.Get(); }

    // From the front, the first one on which keys can do anything
    static Ref<Screen> FindActive(const ScreenList& screens) {
        for (const Ref<Screen>& screen : screens.GetFromFront()) {
            if (!TakesKeys(*screen))
                continue;

            screen->GetFocus().Refresh();
            if (screen->GetFocus().Get() || screen->OnBack)
                return screen;
        }

        return nullptr;
    }

    // The scene has no owner, as in the action stack
    static std::optional<FocusedScreen> FindFocusedScreen() {
        for (const AppStates::ScreensInOrder& one : AppStates::ListScreensFromTop()) {
            if (!one.IsReachable)
                break;
            if (const Ref<Screen> active = FindActive(*one.Screens))
                return FocusedScreen { active, one.State.get() };
        }

        return std::nullopt;
    }

    static Side TurnIntoSide(const Vec2f& direction) {
        if (std::abs(direction.X) > std::abs(direction.Y))
            return direction.X > 0.0f ? Side::Right : Side::Left;

        return direction.Y > 0.0f ? Side::Top : Side::Bottom;
    }

    static bool IsForScreens(const ActionEvent& event) {
        static const std::set<std::string> s_Names = { Str::UIMove, Str::UIAccept, Str::UIBack, Str::UINext, Str::UIPrevious };
        return s_ScreenKeys.Owner && event.Moment != ActionMoment::Ongoing && s_Names.contains(event.Name);
    }

    // The screen is looked for again each time, because the action before this one in the same frame may have closed it
    static void OnAction(const ActionEvent& event) {
        if (!IsForScreens(event))
            return;

        const std::optional<FocusedScreen> focused = FindFocusedScreen();
        if (!focused || s_ScreenKeys.Owner != focused->Owner)
            return;

        ScreenFocus& focus = focused->Active->GetFocus();
        const bool isLetGo = event.Moment == ActionMoment::Stopped || event.Moment == ActionMoment::Canceled;
        if (isLetGo && event.Is(Str::UIMove))
            focus.EndMove();
        else if (isLetGo && event.Is(Str::UIAccept))
            focus.Release();

        if (event.Moment != ActionMoment::Triggered)
            return;

        if (event.Is(Str::UIMove))
            focus.Move(TurnIntoSide(event.Axis2D));
        else if (event.Is(Str::UIAccept))
            focus.Press();
        else if (event.Is(Str::UINext) || event.Is(Str::UIPrevious))
            focus.GoToPage(event.Is(Str::UINext));
        else if (event.Is(Str::UIBack) && focused->Active->OnBack)
            focused->Active->OnBack();
    }

    // For a state its own sets lie over the set UI, so what the game says there wins. In the scene the set lies over what drives the car
    static void TurnOnFor(const std::optional<const AppState*>& owner) {
        if (s_ScreenKeys.Owner)
            Actions::RemoveFromGroup(*s_ScreenKeys.Owner, s_ScreenKeys.Set);

        s_ScreenKeys.Owner = owner;
        if (!owner)
            return;

        const bool isScene = *owner == nullptr;
        s_ScreenKeys.Set = UIActions::FindSet();
        Actions::AddToGroup(*owner, s_ScreenKeys.Set, isScene);

        if (!s_ScreenKeys.Actions.IsListening())
            s_ScreenKeys.Actions = Events::Listen<ActionEvent>(OnAction);
        if (Actions::GetDevice() == InputDevice::Gamepad)
            ScreenFocus::UseKeys();
    }

    // After each layout. The highest state with something to choose gets the keys, and one of its screens the highlight
    void ScreenKeys::Refresh() {
        const std::optional<FocusedScreen> focused = FindFocusedScreen();
        for (const AppStates::ScreensInOrder& one : AppStates::ListScreensFromTop()) {
            for (const Ref<Screen>& screen : one.Screens->GetFromBack())
                screen->GetFocus().SetActive(focused && screen == focused->Active);
        }

        const std::optional<const AppState*> owner = focused ? std::optional(focused->Owner) : std::nullopt;
        if (owner != s_ScreenKeys.Owner)
            TurnOnFor(owner);
    }

    // Its action sets go with it, and another state may get the same address
    void ScreenKeys::Forget(const AppState* state) {
        if (s_ScreenKeys.Owner == state)
            s_ScreenKeys.Owner.reset();
    }

    void ScreenKeys::Reset() {
        s_ScreenKeys = {};
        ScreenFocus::UseMouse();
    }
}
