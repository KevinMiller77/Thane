#include "ScreenList.h"

#include <algorithm>
#include <functional>
#include <tuple>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Debugging/Instrumentor.h>
#include <Graphics/Renderer2D.h>
#include <Utils/UsedNames.h>

#include "Screen.h"
#include "UISettings.h"

namespace Thane {
    Str( Screen );

    Screen& ScreenList::Add(const std::string& name, const NativeScript* script) {
        UsedNames used;
        for (const Ref<Screen>& other : GetFromBack())
            used.Add(other->GetName());

        m_Closing.Forget(name, script);
        const Ref<Screen> added = CreateRef<Screen>();
        added->SetName(used.FindFree(name, Str::Screen));
        added->m_List = this;
        added->m_Script = script;
        added->m_GivenName = name;
        added->m_Order = ++m_LastOrder;
        m_Screens.push_back(added);

        return *added;
    }

    // For a mistake that was reported, so the game can still fill it and goes on
    Screen& ScreenList::AddNotShown(const std::string& name) {
        m_NotShown.push_back(CreateRef<Screen>());
        m_NotShown.back()->SetName(name);

        return *m_NotShown.back();
    }

    void ScreenList::CloseThoseOf(const NativeScript& script) {
        for (const Ref<Screen>& screen : GetFromBack()) {
            if (screen->m_Script == &script)
                screen->Close();
        }
    }

    // Their pictures stay for those that have a motion for it
    void ScreenList::CloseAll() {
        for (const Ref<Screen>& screen : GetFromBack())
            screen->Close();
    }

    // At once, also for one that is closing. Out of the list first, because the destructor of a widget may add more. Closed too, because one of them may be asking a function right now
    void ScreenList::Clear() {
        const std::vector<Ref<Screen>> screens = std::exchange(m_Screens, {});
        const std::vector<Ref<Screen>> notShown = std::exchange(m_NotShown, {});
        for (const Ref<Screen>& screen : screens) {
            screen->m_List = nullptr;
            screen->Close();
        }

        m_Closing = {};
    }

    void ScreenList::DeleteClosed() {
        std::vector<Ref<Screen>> closed;
        for (Ref<Screen>& screen : m_Screens) {
            if (!screen->IsOpen())
                closed.push_back(std::move(screen));
        }

        std::erase(m_Screens, nullptr);
    }

    // By index and with a Ref, because a function that is asked here may add screens or clear the list
    void ScreenList::Update(float seconds, float appSeconds, bool standsStill) {
        THN_PROFILE_FUNCTION();
        DeleteClosed();
        m_Closing.Update(seconds, appSeconds, standsStill);

        for (size_t i = 0; i < m_Screens.size(); i++) {
            const Ref<Screen> screen = m_Screens[i];
            if (!screen->IsOpen())
                continue;

            if (standsStill && !screen->UsesAppTime)
                screen->StandStill(appSeconds);
            else
                screen->Update(screen->UsesAppTime ? appSeconds : seconds, appSeconds);
        }
    }

    void ScreenList::LayOut(const Vec2f& windowInRealPixels) {
        THN_PROFILE_FUNCTION();
        m_RealPixelsPerUIPixel = UISettings::GetCurrent().GetRealPixelsPerUIPixel(windowInRealPixels);
        m_SizeInUIPixels = windowInRealPixels * (1.0f / m_RealPixelsPerUIPixel);

        for (size_t i = 0; i < m_Screens.size(); i++) {
            const Ref<Screen> screen = m_Screens[i];
            if (screen->IsOpen())
                screen->UpdateNew();

            if (screen->IsOpen())
                screen->LayOut(m_SizeInUIPixels);
        }
    }

    // On the same Layer, the one that was added later is on top
    std::vector<Ref<Screen>> ScreenList::GetFromBack() const {
        std::vector<Ref<Screen>> open;
        for (const Ref<Screen>& screen : m_Screens) {
            if (screen->IsOpen())
                open.push_back(screen);
        }

        std::stable_sort(open.begin(), open.end(), [](const Ref<Screen>& below, const Ref<Screen>& above) { return below->Layer < above->Layer; });

        return open;
    }

    std::vector<Ref<Screen>> ScreenList::GetFromFront() const {
        const std::vector<Ref<Screen>> open = GetFromBack();
        return { open.rbegin(), open.rend() };
    }

    // Compared with the last layout, which is what the player sees. True if one of these screens takes it, or something above them did
    bool ScreenList::MoveMouse(const std::optional<Vec2f>& realPixelsFromTopLeft, bool isCovered, MouseHeldBy heldBy) {
        std::optional<Vec2f> place;
        if (realPixelsFromTopLeft)
            place = Vec2f(realPixelsFromTopLeft->X / m_RealPixelsPerUIPixel, m_SizeInUIPixels.Y - realPixelsFromTopLeft->Y / m_RealPixelsPerUIPixel);

        for (const Ref<Screen>& screen : GetFromFront()) {
            ScreenMouse& mouse = screen->GetMouse();
            const bool isHeldElsewhere = heldBy == MouseHeldBy::Screens && !mouse.HoldsMouse();
            isCovered |= mouse.MoveTo(place, isCovered || isHeldElsewhere, heldBy);
        }

        return isCovered;
    }

    bool ScreenList::PressMouse(MouseCode button) {
        const std::vector<Ref<Screen>> screens = GetFromFront();
        return std::any_of(screens.begin(), screens.end(), [&](const Ref<Screen>& screen) { return screen->GetMouse().Press(button); });
    }

    void ScreenList::ReleaseMouse(MouseCode button) {
        for (const Ref<Screen>& screen : GetFromFront())
            screen->GetMouse().Release(button);
    }

    bool ScreenList::TurnWheel(const Vec2f& wheel) {
        const std::vector<Ref<Screen>> screens = GetFromFront();
        return std::any_of(screens.begin(), screens.end(), [&](const Ref<Screen>& screen) { return screen->GetMouse().TurnWheel(wheel); });
    }

    void ScreenList::CancelPresses() {
        for (const Ref<Screen>& screen : GetFromFront())
            screen->LetGo();
    }

    void ScreenList::CancelPressesOf(const NativeScript& script) {
        for (const Ref<Screen>& screen : GetFromFront()) {
            if (screen->m_Script == &script)
                screen->LetGo();
        }
    }

    bool ScreenList::HoldsMouse() const {
        const std::vector<Ref<Screen>> screens = GetFromBack();
        return std::any_of(screens.begin(), screens.end(), [](const Ref<Screen>& screen) { return screen->GetMouse().HoldsMouse(); });
    }

    void ScreenList::Draw() const {
        if (!m_Screens.empty() || !m_Closing.Get().empty())
            Renderer2D::DrawOnScreen(m_SizeInUIPixels, [&] { DrawFromBack(); });
    }

    // One that is closing stays between the others where it was
    void ScreenList::DrawFromBack() const {
        struct Drawn {
            int Layer;
            uint64_t Order;
            std::function<void(float)> Draw;
        };

        std::vector<Drawn> all;
        for (const Ref<Screen>& screen : GetFromBack())
            all.push_back({ screen->Layer, screen->m_Order, [screen](float realPixels) { screen->Draw(realPixels); } });
        for (const ClosingScreen& closing : m_Closing.Get())
            all.push_back({ closing.Layer, closing.Order, [closing](float realPixels) { closing.Draw(realPixels); } });

        std::sort(all.begin(), all.end(), [](const Drawn& below, const Drawn& above) { return std::tie(below.Layer, below.Order) < std::tie(above.Layer, above.Order); });
        for (const Drawn& one : all)
            one.Draw(m_RealPixelsPerUIPixel);
    }
}
