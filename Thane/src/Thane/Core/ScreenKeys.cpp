#include "ScreenKeys.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <Actions/Actions.h>
#include <Events/Events.h>
#include <Events/Listener.h>
#include <UI/HeldKey.h>
#include <UI/Highlight.h>
#include <UI/Screen.h>
#include <UI/UIActions.h>
#include <Utils/Logging.h>

#include "AppStates.h"

namespace Thane {
    static constexpr float s_SecondsUntilWarning = 1.0f;

    struct FocusedScreen {
        Ref<Screen> Active;
        const AppState* Owner = nullptr;
    };

    struct ScreenKeysState {
        WidgetLink Screen;

        Ref<ActionSet> Set;
        const AppState* Owner = nullptr;
        bool CanGoBack = false;
        Listener Actions;

        std::map<const AppState*, float> SecondsTrapped;
        std::set<std::string> WarnedAbout;
    };

    static ScreenKeysState s_ScreenKeys;

    static bool TakesKeys(const Screen& screen) { return screen.TakesFocus && screen.IsOpen() && screen.IsShown.Get(); }

    static bool AnswersKeys(Screen& screen) { return screen.GetFocus().Get() || screen.OnBack; }

    // From the front, the first one that is there for keys, also while its buttons are all off or hidden for a moment
    static Ref<Screen> FindActive(const ScreenList& screens) {
        for (const Ref<Screen>& screen : screens.GetFromFront()) {
            if (!TakesKeys(*screen))
                continue;

            screen->GetFocus().Refresh();
            if (AnswersKeys(*screen) || ScreenFocus::HasAnyInside(*screen))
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

    static bool IsForScreens(const ActionEvent& event) {
        static const std::set<std::string> s_Names = { Str::UIMove, Str::UIAccept, Str::UIBack, Str::UINext, Str::UIPrevious };
        return s_ScreenKeys.Screen && (event.Moment != ActionMoment::Ongoing || event.Is(Str::UIMove)) && s_Names.contains(event.Name);
    }

    // Nothing if the project has a set UI of its own in which a held key doesn't go on
    static std::optional<float> FindRepeatDelay() {
        if (!s_ScreenKeys.Set)
            return std::nullopt;

        const std::vector<Action>& actions = s_ScreenKeys.Set->GetActions();
        const auto move = std::find_if(actions.begin(), actions.end(), [](const Action& action) { return action.Name == Str::UIMove; });
        const bool repeats = move != actions.end() && move->When.Rule == ActionRule::Repeat;
        return repeats ? std::optional(move->When.Seconds) : std::nullopt;
    }

    // The screen is looked for again each time, because the action before this one in the same frame may have closed it. The next one gets keys only once it is laid out
    static void OnAction(const ActionEvent& event) {
        if (!IsForScreens(event))
            return;

        const std::optional<FocusedScreen> focused = FindFocusedScreen();
        if (!focused || focused->Active.get() != ScreenKeys::GetScreen())
            return;

        ScreenFocus& focus = focused->Active->GetFocus();
        const bool isLetGo = event.Moment == ActionMoment::Stopped || event.Moment == ActionMoment::Canceled;
        if (isLetGo && event.Is(Str::UIMove))
            HeldKey::LetGoOfSide();
        else if (isLetGo && event.Is(Str::UIAccept))
            HeldKey::LetGoOfPress();
        else if (const std::optional<Side> side = event.Is(Str::UIMove) ? HeldKey::FindStep(event, FindRepeatDelay()) : std::nullopt)
            focus.Move(*side);

        if (event.Moment != ActionMoment::Triggered)
            return;

        if (event.Is(Str::UIAccept))
            focus.Press();
        else if (event.Is(Str::UINext) || event.Is(Str::UIPrevious))
            focus.GoToPage(event.Is(Str::UINext));
        else if (event.Is(Str::UIBack) && focused->Active->OnBack)
            focused->Active->OnBack();
    }

    // While the stick is held, and not once for each moment, because it goes on as time does
    void ScreenKeys::Scroll(float seconds) {
        const Vec2f stick = s_ScreenKeys.Screen ? Actions::GetAxis2D(Str::UIScroll) : Vec2f();
        const std::optional<FocusedScreen> focused = stick != Vec2f() ? FindFocusedScreen() : std::nullopt;
        if (focused && focused->Active.get() == GetScreen())
            focused->Active->GetFocus().Scroll(stick, seconds);
    }

    Screen* ScreenKeys::GetScreen() { return static_cast<Screen*>(s_ScreenKeys.Screen.Get()); }

    // What is held was for the one that had them, and nobody has seen a highlight on the new one yet
    void ScreenKeys::SetScreen(Screen* screen) {
        if (screen == GetScreen())
            return;

        s_ScreenKeys.Screen = screen;
        Highlight::MoveTo(nullptr);
        HeldKey::LetGo();
    }

    // Put in anew for each screen, because what is held then doesn't count in it before it was let go. For a state its own sets lie over the set UI, so what the game says there wins. In the scene the set lies over what drives the car
    static void TurnOnFor(const std::optional<FocusedScreen>& focused, bool canGoBack) {
        const bool isNewOwner = focused && (!s_ScreenKeys.Set || s_ScreenKeys.Owner != focused->Owner);
        if (s_ScreenKeys.Set)
            Actions::RemoveFromGroup(s_ScreenKeys.Owner, s_ScreenKeys.Set);

        s_ScreenKeys.Set = nullptr;
        s_ScreenKeys.CanGoBack = canGoBack;
        if (!focused)
            return;

        const bool isScene = !focused->Owner;
        s_ScreenKeys.Owner = focused->Owner;
        s_ScreenKeys.Set = canGoBack ? UIActions::FindSet() : UIActions::FindSetWithoutBack();
        HeldKey::LetGo();
        Actions::AddToGroup(focused->Owner, s_ScreenKeys.Set, isScene);

        if (!s_ScreenKeys.Actions.IsListening())
            s_ScreenKeys.Actions = Events::Listen<ActionEvent>(OnAction);
        if (isNewOwner && Actions::GetDevice() == InputDevice::Gamepad)
            Highlight::Use(HighlightedBy::Keys);
        else if (isNewOwner)
            Highlight::OpenNextMenu();
    }

    // One with action sets of its own can have a way out in them
    static bool IsTrap(const AppStates::ScreensInOrder& one) {
        const bool blocksAll = one.State && one.IsReachable && one.State->Blocks == ActionBlocks::Everything && one.State->ActionSets.empty();
        if (!blocksAll || s_ScreenKeys.WarnedAbout.contains(one.State->GetName()))
            return false;

        const std::vector<Ref<Screen>> screens = one.Screens->GetFromFront();
        const bool canBeUsed = std::any_of(screens.begin(), screens.end(), [](const Ref<Screen>& screen) { return TakesKeys(*screen); });

        const Ref<Screen> active = FindActive(*one.Screens);
        return canBeUsed && !(active && AnswersKeys(*active));
    }

    // Once for each name, and only after a while, because a menu can fade in or show its buttons once something is loaded
    void ScreenKeys::WarnWithoutWayOut(float seconds) {
        for (const AppStates::ScreensInOrder& one : AppStates::ListScreensFromTop()) {
            if (!IsTrap(one)) {
                s_ScreenKeys.SecondsTrapped.erase(one.State.get());
                continue;
            }

            const auto [trapped, isNew] = s_ScreenKeys.SecondsTrapped.try_emplace(one.State.get(), 0.0f);
            if (!isNew)
                trapped->second += seconds;
            if (trapped->second < s_SecondsUntilWarning)
                continue;

            s_ScreenKeys.WarnedAbout.insert(one.State->GetName());
            LOG_WRN("[UI] The state %s blocks all actions, and its screens have nothing to choose and no OnBack. With a gamepad nobody gets out\n", one.State->GetName().c_str());
        }
    }

    // After each layout. The highest state with something to choose gets the keys, and one of its screens the highlight
    void ScreenKeys::Refresh() {
        const std::optional<FocusedScreen> focused = FindFocusedScreen();
        Screen* screen = focused ? focused->Active.get() : nullptr;
        const bool canGoBack = screen && screen->OnBack;
        const bool hasSet = s_ScreenKeys.Set != nullptr, needsSet = screen != nullptr;
        if (screen != GetScreen() || hasSet != needsSet || canGoBack != s_ScreenKeys.CanGoBack)
            TurnOnFor(focused, canGoBack);
        SetScreen(screen);

        for (const AppStates::ScreensInOrder& one : AppStates::ListScreensFromTop()) {
            for (const Ref<Screen>& other : one.Screens->GetFromBack())
                other->ShowNewFocus();
        }
    }

    // Its action sets go with it, and another state may get the same address
    void ScreenKeys::Forget(const AppState* state) {
        s_ScreenKeys.SecondsTrapped.erase(state);
        if (s_ScreenKeys.Owner == state)
            s_ScreenKeys.Set = nullptr;
    }

    void ScreenKeys::Reset() {
        s_ScreenKeys = {};
        HeldKey::LetGo();
        Highlight::Reset();
    }
}
