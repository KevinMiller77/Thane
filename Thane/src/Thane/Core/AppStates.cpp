#include "AppStates.h"

#include <deque>
#include <functional>
#include <optional>
#include <set>
#include <typeindex>
#include <utility>

#include <Actions/Actions.h>
#include <Core/Input.h>
#include <Events/MouseEvent.h>
#include <Graphics/Renderer2D.h>
#include <Scene/Scenes.h>
#include <UI/ClosingScreens.h>
#include <UI/Highlight.h>
#include <UI/Screen.h>
#include <UI/UISettings.h>
#include <Utils/Logging.h>
#include <Utils/UsedNames.h>

#include "ScreenKeys.h"

namespace Thane {
    Str( AppState );

    using ScreensInOrder = AppStates::ScreensInOrder;

    static constexpr int s_MaxChangesInFrame = 32;

    struct GoneState {
        size_t Place;
        std::type_index Type;
        std::string Name;
        ClosingScreens Closing;
    };

    struct AppStatesState {
        std::vector<Ref<AppState>> FromBottom;
        std::deque<std::function<void()>> Changes;

        std::vector<GoneState> Gone;
        Vec2f WindowInRealPixels;

        std::optional<Vec2f> MouseInPoints;
        std::set<MouseCode> HeldButtons;
        float RealPixelsPerPoint = 1.0f;
    };

    static AppStatesState s_AppStates;

    static size_t FindState(const AppState* state) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        return std::find_if(states.begin(), states.end(), [&](const Ref<AppState>& other) { return other.get() == state; }) - states.begin();
    }

    static bool IsStateOn(const AppState* state) {
        return FindState(state) < s_AppStates.FromBottom.size();
    }

    static void MakeStateNameUnique(AppState& state) {
        UsedNames used;
        for (const Ref<AppState>& other : s_AppStates.FromBottom) {
            if (other.get() != &state)
                used.Add(other->GetName());
        }

        state.SetName(used.FindFree(state.GetName(), Str::AppState));
    }

    // Not in the state, because that isn't kept for them. They lie below the state that has its place now
    static void KeepPictures(AppState& state, size_t place) {
        ScreenList& screens = state.GetScreens();
        screens.CloseAll();
        if (!screens.GetClosing().Get().empty()) {
            const auto isAbove = [&](const GoneState& gone) { return gone.Place > place; };
            const auto next = std::find_if(s_AppStates.Gone.begin(), s_AppStates.Gone.end(), isAbove);
            s_AppStates.Gone.insert(next, { place, typeid(state), state.GetName(), std::move(screens.GetClosing()) });
        }

        screens.Clear();
    }

    // When the same state is opened again, the new one takes the place of the old picture
    static void ForgetPictures(const AppState& state) {
        std::erase_if(s_AppStates.Gone, [&](const GoneState& gone) { return gone.Type == typeid(state) && gone.Name == state.GetName(); });
    }

    static void MoveDownPicturesAbove(size_t place) {
        for (GoneState& gone : s_AppStates.Gone) {
            if (gone.Place > place)
                gone.Place--;
        }
    }

    static void AddState(const Ref<AppState>& state) {
        if (IsStateOn(state.get())) {
            LOG_INF("[App] The state %s is already on, so it isn't pushed again\n", state->GetName().c_str());
            return;
        }

        MakeStateNameUnique(*state);
        ForgetPictures(*state);
        s_AppStates.FromBottom.push_back(state);
        Actions::AddGroup(state.get(), state->Blocks, state->ActionSets);
        state->RunAttach();
    }

    static void WarnThatItIsOff(const std::string& name) { LOG_WRN("[App] The state %s isn't on, so it can't be popped\n", name.c_str()); }

    static void RemoveState(const AppState* state, const std::string& name) {
        size_t index = FindState(state);
        if (index == s_AppStates.FromBottom.size()) {
            WarnThatItIsOff(name);
            return;
        }

        Ref<AppState> removed = s_AppStates.FromBottom[index];
        removed->GetScreens().CancelPresses();
        removed->RunDetach();
        Actions::RemoveGroup(state);
        s_AppStates.FromBottom.erase(s_AppStates.FromBottom.begin() + index);
        KeepPictures(*removed, index);
        MoveDownPicturesAbove(index);
        ScreenKeys::Forget(state);
    }

    static void ReplaceState(const Ref<AppState>& from, const Ref<AppState>& to) {
        size_t index = FindState(from.get());
        if (index == s_AppStates.FromBottom.size() || IsStateOn(to.get())) {
            LOG_WRN("[App] Can't swap the state %s for %s, because the first has to be on and the second off\n", from->GetName().c_str(), to->GetName().c_str());
            return;
        }

        from->GetScreens().CancelPresses();
        from->RunDetach();
        s_AppStates.FromBottom[index] = to;
        MakeStateNameUnique(*to);
        Actions::ReplaceGroup(from.get(), to.get(), to->Blocks, to->ActionSets);
        KeepPictures(*from, index);
        ForgetPictures(*to);
        ScreenKeys::Forget(from.get());
        to->RunAttach();
    }

    static void RemoveAllStates() {
        while (!s_AppStates.FromBottom.empty()) {
            const AppState* top = s_AppStates.FromBottom.back().get();
            RemoveState(top, top->GetName());
        }
    }

    static void AddChange(bool hasStates, const std::function<void()>& change) {
        if (hasStates)
            s_AppStates.Changes.push_back(change);
        else
            LOG_ERR("[App] Can't turn a state on or off that is null\n");
    }

    // One that is on is no change, or a game that pushes in every frame would hold up all who wait until none is left
    void AppStates::Push(const Ref<AppState>& state) {
        const bool staysOn = state && IsStateOn(state.get()) && s_AppStates.Changes.empty();
        if (staysOn)
            return;

        AddChange(state != nullptr, [=] { AddState(state); });
    }

    void AppStates::Pop(const Ref<AppState>& state) {
        Pop(state.get());
    }

    // As with Push, one that is off is no change
    void AppStates::Pop(const AppState* state) {
        std::string name = state ? state->GetName() : "";
        const bool staysOff = state && !IsStateOn(state) && s_AppStates.Changes.empty();
        if (staysOff) {
            WarnThatItIsOff(name);
            return;
        }

        AddChange(state != nullptr, [=] { RemoveState(state, name); });
    }

    void AppStates::Swap(const Ref<AppState>& from, const Ref<AppState>& to) {
        AddChange(from && to, [=] { ReplaceState(from, to); });
    }

    void AppStates::Use(const std::vector<Ref<AppState>>& states) {
        bool hasStates = std::find(states.begin(), states.end(), nullptr) == states.end();
        AddChange(hasStates, [=] {
            RemoveAllStates();
            std::for_each(states.begin(), states.end(), AddState);
        });
    }

    const std::vector<Ref<AppState>>& AppStates::GetFromBottom() {
        return s_AppStates.FromBottom;
    }

    static bool HasStateThat(bool AppState::* stopsBelow) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        return std::any_of(states.begin(), states.end(), [&](const Ref<AppState>& state) { return (*state).*stopsBelow; });
    }

    bool AppStates::HidesScene() { return HasStateThat(&AppState::HidesBelow); }

    // The highest state that pauses or hides, and those above it
    static std::vector<Ref<AppState>> GetStatesFrom(bool AppState::* stopsBelow) {
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        auto highest = std::find_if(states.rbegin(), states.rend(), [&](const Ref<AppState>& state) { return (*state).*stopsBelow; });

        return { highest != states.rend() ? highest.base() - 1 : states.begin(), states.end() };
    }

    void AppStates::StartFrame() {
        for (const Ref<AppState>& state : s_AppStates.FromBottom)
            state->StartFrame();
    }

    void AppStates::OnFixedUpdate(float dt) {
        for (const Ref<AppState>& state : GetStatesFrom(&AppState::PausesBelow))
            state->RunFixedUpdate(dt);
    }

    // Those below a pause stand still, but for their timers with the app's time
    void AppStates::OnUpdate(float ts) {
        const std::vector<Ref<AppState>> states = s_AppStates.FromBottom;
        const size_t pausedCount = states.size() - GetStatesFrom(&AppState::PausesBelow).size();
        for (size_t i = 0; i < states.size(); i++) {
            if (i < pausedCount)
                states[i]->RunUpdateInPause(ts);
            else
                states[i]->RunUpdate(ts);
        }
    }

    // Each state with its screens, then the scene's. Below a state that hides or blocks everything, the mouse and keys reach none
    std::vector<ScreensInOrder> AppStates::ListScreensFromTop() {
        std::vector<ScreensInOrder> all;
        bool isReachable = true;
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        for (auto state = states.rbegin(); state != states.rend(); ++state) {
            all.push_back({ &(*state)->GetScreens(), *state, isReachable });
            isReachable &= !(*state)->HidesBelow && (*state)->Blocks != ActionBlocks::Everything;
        }

        if (Scene* scene = Scenes::GetCurrent())
            all.push_back({ &scene->GetScreens(), nullptr, isReachable });

        return all;
    }

    static MouseHeldBy FindWhoHoldsMouse(const std::vector<ScreensInOrder>& all) {
        if (std::any_of(all.begin(), all.end(), [](const ScreensInOrder& one) { return one.Screens->HoldsMouse(); }))
            return MouseHeldBy::Screens;

        return s_AppStates.HeldButtons.empty() ? MouseHeldBy::Nobody : MouseHeldBy::Others;
    }

    // Once a frame too, because a screen can change under a mouse that stands still
    void AppStates::PointAtScreens() {
        const std::vector<ScreensInOrder> all = ListScreensFromTop();
        for (const ScreensInOrder& one : all) {
            if (!one.IsReachable || Scenes::IsTransitionBlocking())
                one.Screens->CancelPresses();
        }

        const MouseHeldBy heldBy = FindWhoHoldsMouse(all);
        std::optional<Vec2f> mouse;
        if (s_AppStates.MouseInPoints)
            mouse = *s_AppStates.MouseInPoints * s_AppStates.RealPixelsPerPoint;

        bool isCovered = false;
        for (const ScreensInOrder& one : all)
            isCovered = one.Screens->MoveMouse(mouse, isCovered || !one.IsReachable, heldBy);

        ScreenMouse::SetHasMoved(false);
    }

    // Another window gets the moves and the releases now
    void AppStates::LetGoOfMouse() {
        s_AppStates.MouseInPoints.reset();
        s_AppStates.HeldButtons.clear();
        for (const ScreensInOrder& one : ListScreensFromTop())
            one.Screens->CancelPresses();
    }

    // While a screen holds the mouse, its moves are for nobody else. One that debug tools took is over none of the screens
    static void FollowMouse(Event& event) {
        if (event.GetEventType() == EventType::MouseMoved) {
            const bool isHeld = FindWhoHoldsMouse(AppStates::ListScreensFromTop()) == MouseHeldBy::Screens;
            const Vec2f place = static_cast<MouseMovedEvent&>(event).getPos();
            if (s_AppStates.MouseInPoints != place) {
                ScreenMouse::SetHasMoved(true);
                Highlight::HearMouse();
            }

            s_AppStates.MouseInPoints = place;
            if (event.IsHandled() && !isHeld)
                s_AppStates.MouseInPoints.reset();
            if (isHeld)
                event.Handle();
        } else if (event.GetEventType() == EventType::MouseGone) {
            s_AppStates.MouseInPoints.reset();
        } else if (event.GetEventType() == EventType::MouseButtonPressed) {
            Highlight::HearMouse();
        } else if (event.GetEventType() == EventType::MouseButtonReleased) {
            s_AppStates.HeldButtons.erase(static_cast<MouseButtonReleasedEvent&>(event).GetButton());
        } else if (event.GetEventType() == EventType::WindowLostFocus && !Input::IsScripted()) {
            AppStates::LetGoOfMouse();
        }
    }

    // A release goes through to everybody, or something would stay pressed
    static void TellScreens(const ScreensInOrder& one, Event& event) {
        if (event.GetEventType() == EventType::MouseButtonReleased)
            one.Screens->ReleaseMouse(static_cast<MouseButtonReleasedEvent&>(event).GetButton());

        if (event.IsHandled() || !one.IsReachable || Scenes::IsTransitionBlocking())
            return;

        if (event.GetEventType() == EventType::MouseButtonPressed && one.Screens->PressMouse(static_cast<MouseButtonPressedEvent&>(event).GetButton()))
            event.Handle();

        if (event.GetEventType() == EventType::MouseScrolled) {
            const auto& scroll = static_cast<const MouseScrolledEvent&>(event);
            if (one.Screens->TurnWheel({ scroll.GetXOffset(), scroll.GetYOffset() }))
                event.Handle();
        }
    }

    // From the top down, for each state first its screens and then itself. A press is noted before, because a game can open a dialog of the system in it, which gets the release
    void AppStates::OnEvent(Event& event) {
        FollowMouse(event);
        if (event.IsInCategory(EventCategoryMouseButton))
            PointAtScreens();
        if (event.GetEventType() == EventType::MouseButtonPressed)
            s_AppStates.HeldButtons.insert(static_cast<MouseButtonPressedEvent&>(event).GetButton());

        for (const ScreensInOrder& one : ListScreensFromTop()) {
            TellScreens(one, event);
            if (one.State && !event.IsHandled())
                one.State->OnPlatformEvent(event);
        }
    }

    void AppStates::OnImGuiRender() {
        for (const Ref<AppState>& state : s_AppStates.FromBottom)
            state->OnImGuiRender();
    }

    // What a state hides goes at once, the scene's too. Else it would wait there and show up when that state goes
    static void DropHiddenPictures() {
        if (!AppStates::HidesScene())
            return;

        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        const size_t hidden = states.size() - GetStatesFrom(&AppState::HidesBelow).size();
        for (size_t i = 0; i < hidden; i++)
            states[i]->GetScreens().GetClosing() = {};
        std::erase_if(s_AppStates.Gone, [&](const GoneState& gone) { return gone.Place <= hidden; });

        if (Scene* scene = Scenes::GetCurrent())
            scene->GetScreens().GetClosing() = {};
    }

    void AppStates::UpdateScreens(float ts) {
        ScreenKeys::Scroll(ts);
        ScreenKeys::WarnWithoutWayOut(ts);
        const std::vector<Ref<AppState>>& states = s_AppStates.FromBottom;
        const size_t paused = states.size() - GetStatesFrom(&AppState::PausesBelow).size();
        for (size_t i = 0; i < states.size(); i++)
            states[i]->GetScreens().Update(ts, ts, i < paused);

        for (GoneState& gone : s_AppStates.Gone)
            gone.Closing.Update(ts, ts, false);
        std::erase_if(s_AppStates.Gone, [](const GoneState& gone) { return gone.Closing.Get().empty(); });
        DropHiddenPictures();
    }

    void AppStates::LayOutScreens(const Vec2f& windowInRealPixels, float realPixelsPerPoint) {
        s_AppStates.RealPixelsPerPoint = realPixelsPerPoint;
        s_AppStates.WindowInRealPixels = windowInRealPixels;
        for (const Ref<AppState>& state : s_AppStates.FromBottom)
            state->GetScreens().LayOut(windowInRealPixels);

        ScreenKeys::Refresh();
    }

    // Those below the state at this place, or above all states
    std::vector<const ClosingScreens*> AppStates::FindPicturesAt(size_t place) {
        std::vector<const ClosingScreens*> pictures;
        for (const GoneState& gone : s_AppStates.Gone) {
            if (gone.Place == place)
                pictures.push_back(&gone.Closing);
        }

        return pictures;
    }

    // Each state that is seen, and the pictures of those that went where they were. What a state hides, it hides of them too
    std::vector<AppStates::DrawnInOrder> AppStates::ListDrawnFromBottom() {
        std::vector<DrawnInOrder> drawn;
        const auto addPicturesAt = [&](size_t place) {
            for (const ClosingScreens* pictures : FindPicturesAt(place))
                drawn.push_back({ nullptr, pictures });
        };

        const std::vector<Ref<AppState>> shown = GetStatesFrom(&AppState::HidesBelow);
        const size_t hidden = s_AppStates.FromBottom.size() - shown.size();
        if (!HidesScene())
            addPicturesAt(0);

        for (size_t i = 0; i < shown.size(); i++) {
            drawn.push_back({ shown[i] });
            addPicturesAt(hidden + i + 1);
        }

        return drawn;
    }

    // Pictures are as large as the screens of a state are now, also after the window has changed
    void AppStates::Draw() {
        const float realPixelsPerUIPixel = UISettings::GetCurrent().GetRealPixelsPerUIPixel(s_AppStates.WindowInRealPixels);
        for (const DrawnInOrder& one : ListDrawnFromBottom()) {
            if (one.Pictures) {
                one.Pictures->Draw(s_AppStates.WindowInRealPixels * (1.0f / realPixelsPerUIPixel), realPixelsPerUIPixel);
                continue;
            }

            Renderer2D::DrawOnScreen([&](const Vec2f& screenSize) { one.State->OnDraw(screenSize); });
            one.State->GetScreens().Draw();
        }
    }

    bool AppStates::HasWaitingChanges() { return !s_AppStates.Changes.empty(); }

    void AppStates::ApplyChanges() {
        for (int count = 0; !s_AppStates.Changes.empty(); count++) {
            if (count == s_MaxChangesInFrame) {
                LOG_ERR("[App] The states changed %d times in one frame, so the rest is dropped. Does a state push another one each time?\n", count);
                s_AppStates.Changes.clear();
                break;
            }

            std::function<void()> change = std::move(s_AppStates.Changes.front());
            s_AppStates.Changes.pop_front();
            change();
        }

        Scenes::SetPaused(HasStateThat(&AppState::PausesBelow));
    }

    void AppStates::Shutdown() {
        RemoveAllStates();
        s_AppStates = {};
        ScreenMouse::SetHasMoved(false);
        ScreenKeys::Reset();
    }

    void AppState::Close() { AppStates::Pop(this); }

    // Not in its constructor. A script may have made the state, and all functions given there would end with that script
    Screen& AppState::AddScreen(const std::string& name) {
        if (IsStateOn(this)) {
            Screen& screen = m_Screens.Add(name);
            screen.TakesFocus = true;
            return screen;
        }

        LOG_ERR("[App] The state %s adds a screen while it isn't on, such as in its constructor, so the screen isn't shown. Use OnAttach\n", GetName().c_str());
        return m_Screens.AddNotShown(name);
    }
}
