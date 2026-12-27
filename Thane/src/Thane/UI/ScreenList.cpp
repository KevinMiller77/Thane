#include "ScreenList.h"

#include <algorithm>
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

        const Ref<Screen> added = CreateRef<Screen>();
        added->SetName(used.FindFree(name, Str::Screen));
        added->m_Script = script;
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

    // Out of the list first, because the destructor of a widget may add more. Closed too, because one of them may be asking a function right now
    void ScreenList::Clear() {
        const std::vector<Ref<Screen>> screens = std::exchange(m_Screens, {});
        const std::vector<Ref<Screen>> notShown = std::exchange(m_NotShown, {});
        for (const Ref<Screen>& screen : screens)
            screen->Close();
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
        const std::vector<Ref<Screen>> screens = GetFromBack();
        if (screens.empty())
            return;

        Renderer2D::DrawOnScreen(m_SizeInUIPixels, [&] {
            for (const Ref<Screen>& screen : screens)
                screen->Draw(m_RealPixelsPerUIPixel);
        });
    }
}
