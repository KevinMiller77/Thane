#include "Screen.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <Core/ScreenKeys.h>
#include <Core/ThaneCommon.h>
#include <Debugging/Instrumentor.h>
#include <Graphics/Renderer2D.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

#include "ClosingScreens.h"
#include "HeldKey.h"
#include "ScreenList.h"
#include "UISettings.h"

namespace Thane {
    Str( Screen );

    static constexpr int s_MostLayouts = 4;

    LogStr( DidYouMean, ". Did you mean " );

    Screen::Screen() {
        m_TypeName = Str::Screen;
        m_Name = Str::Screen;
        m_Screen = this;
    }

    // While its names are still there, because the destructor of a widget may use them
    Screen::~Screen() {
        Clear();
        m_Screen = nullptr;
        DeleteRemoved();
    }

    void Screen::LetGo() {
        m_Mouse.CancelPresses();
        if (ScreenKeys::GetScreen() == this)
            HeldKey::EndUse();
    }

    // What is held is let go first, while its widgets can still tell the game
    void Screen::Close() {
        LetGo();
        if (ScreenList* list = std::exchange(m_List, nullptr)) {
            if (const std::optional<ClosingScreen> closing = FindClosing())
                list->KeepClosing(*closing);
        }

        LeaveScreen();
        m_TimedCalls.StopAll();
    }

    // What changes with time comes first, so a function that is asked now sees where it is. Its OnDone may close the screen, and then nothing is asked any more
    void Screen::Update(float seconds, float appSeconds) {
        THN_PROFILE_FUNCTION();
        BeginFrame(appSeconds);
        if (m_SecondsOpen)
            *m_SecondsOpen += seconds;

        m_TimedCalls.Update(seconds, appSeconds);
        if (IsOpen())
            UpdateValues(seconds);
    }

    // What goes on in a pause is only what was given UsesAppTime
    void Screen::StandStill(float appSeconds) {
        BeginFrame(appSeconds);
        m_TimedCalls.UpdateInPause(appSeconds);
    }

    // What was removed goes also while nothing is asked, or it would pile up. Looks have the time of the app, so a button in a pause still lights up
    void Screen::BeginFrame(float appSeconds) {
        m_LookSeconds += appSeconds;
        m_LastSeen = m_PlacedIn;
        m_Focus.BeginFrame();

        DeleteRemoved();
        for (const Scope<Widget>& standIn : m_StandIns)
            standIn->DeleteRemoved();
    }

    // From the first time it is shown, so one that waits for a function in IsShown still comes in
    void Screen::BeginOpening() {
        if (m_SecondsOpen || !IsShown.Get())
            return;

        m_SecondsOpen = 0.0;
        if (!std::isfinite(Opening.Seconds) || Opening.Seconds < 0.0f)
            LOG_ERR("[UI] Opening of %s takes %.2f seconds, which is no time, so it is there at once\n", m_Name.c_str(), Opening.Seconds);
    }

    // Where the way in is now. An ease can go past its end, and that is only for the place
    ScreenMotion Screen::GetOpeningNow() const {
        const bool isOnItsWay = std::isfinite(Opening.Seconds) && m_SecondsOpen.value_or(0.0) < Opening.Seconds;
        if (!isOnItsWay)
            return {};

        const float left = 1.0f - Opening.Ease.Apply((float)(m_SecondsOpen.value_or(0.0) / Opening.Seconds));

        ScreenMotion now;
        now.Offset = Opening.Offset * left;
        now.Opacity = std::clamp(1.0f + (Opening.Opacity - 1.0f) * left, 0.0f, 1.0f);

        return now;
    }

    // Nothing if it has no motion or isn't seen, such as below a state that hides it: then it was laid out but not drawn. What stays knows only its picture, so nothing of the game is asked any more
    std::optional<ClosingScreen> Screen::FindClosing() {
        const bool wasDrawn = m_DrawnIn > 0;
        const bool isSeen = IsShown.Get() && m_PlacedIn > 0 && (!wasDrawn || m_DrawnIn == m_PlacedIn);
        if (!isSeen || Closing.Seconds == 0.0f)
            return std::nullopt;

        if (!std::isfinite(Closing.Seconds) || Closing.Seconds < 0.0f) {
            LOG_ERR("[UI] Closing of %s takes %.2f seconds, which is no time, so it goes at once\n", m_Name.c_str(), Closing.Seconds);
            return std::nullopt;
        }

        if (wasDrawn && !m_Picture) {
            LOG_ERR("[UI] Closing of %s was set after the screen was last drawn, so there is no picture of it, and it goes at once. Set it when the screen is made\n", m_Name.c_str());
            return std::nullopt;
        }

        return ClosingScreen {
            .Name = m_GivenName, .Script = m_Script, .Layer = Layer, .Order = m_Order, .UsesAppTime = UsesAppTime,
            .Picture = m_Picture, .Drawn = wasDrawn ? m_DrawnMotion : GetOpeningNow(), .Closing = Closing,
        };
    }

    // Again when a list has found out how much of it is seen. What it asks the game for then may close the screen
    void Screen::LayOut(const Vec2f& sizeInUIPixels) {
        THN_PROFILE_FUNCTION();
        BeginOpening();

        for (int i = 0; i < s_MostLayouts && IsOpen(); i++) {
            m_NeedsAnotherLayout = false;
            UpdateLooks();

            m_PlacedIn++;
            m_Box = AABB2D { Vec2f(), sizeInUIPixels }.GetMoved(Offset + GetOpeningNow().Offset);
            PlaceChildren(GetBoxInside(m_Box));
            if (!m_NeedsAnotherLayout)
                return;

            UpdateNewValues();
        }
    }

    // In the same frame, or a menu would be seen for a moment without its focus, and the one behind it with two
    void Screen::ShowNewFocus() {
        if (m_Focus.NeedsLayout())
            LayOut(m_Box.GetSize());
    }

    // Inside a scene of Renderer2D whose unit is a UI pixel
    void Screen::Draw(float realPixelsPerUIPixel) {
        THN_PROFILE_FUNCTION();
        const bool isSeen = IsShown.Get() && m_PlacedIn > 0;
        if (isSeen)
            m_DrawnIn = m_PlacedIn;

        m_DrawnMotion = GetOpeningNow();
        const bool isKept = isSeen && Closing.Seconds > 0.0f;
        if (!isKept)
            m_Picture = nullptr;
        else if (!m_Picture)
            m_Picture = CreateRef<RecordedDrawing>();

        const auto draw = [&] { Widget::Draw(m_DrawnMotion.Opacity, realPixelsPerUIPixel); };
        if (isKept)
            Renderer2D::Record(*m_Picture, draw);
        else if (isSeen)
            draw();

        Renderer2D::SetOpacity(1.0f);
    }

    // Its own style lies over the one of the game
    void Screen::UpdateLooks() {
        std::vector<Ref<UIStyle>> styles;
        std::vector<uint64_t> revisions;
        for (const Ref<UIStyle>& style : { Style.Get(), UISettings::FindCurrentStyle() }) {
            if (!style || style->CouldNotBeLoaded())
                continue;

            styles.push_back(style);
            revisions.push_back(style->GetRevision());
        }

        if (revisions != m_StyleRevisions) {
            m_Styles = styles;
            m_StyleRevisions = revisions;
            m_StyleChanges++;
        }

        UpdateLook(styles);
    }

    void Screen::CheckLookName(const Widget& widget, std::vector<Ref<UIStyle>> styles) {
        styles.push_back(UIStyle::GetEngineStyle());

        const std::string& name = widget.Style;
        const bool isKnown = name.empty() || std::any_of(styles.begin(), styles.end(), [&](const Ref<UIStyle>& style) { return style->GetLooks().contains(name); });
        if (isKnown || !m_ReportedLooks.insert(name).second)
            return;

        std::vector<std::string> known;
        for (const Ref<UIStyle>& style : styles) {
            for (const auto& [knownName, look] : style->GetLooks())
                known.push_back(knownName);
        }

        const std::string hint = known.empty() ? "" : LogStr::DidYouMean + FindClosest(name, known) + "?";
        LOG_ERR("[UI] %s on %s wants the look %s, which no style has%s\n", widget.GetName().c_str(), m_Name.c_str(), name.c_str(), hint.c_str());
    }

    Widget* Screen::FindWidget(const Widget& parent, const std::string& name) {
        for (const Scope<Widget>& child : parent.m_Children) {
            if (child->m_IsRemoved)
                continue;
            if (child->m_Name == name)
                return child.get();
            if (Widget* found = FindWidget(*child, name))
                return found;
        }

        return nullptr;
    }

    void Screen::ListNames(const Widget& parent, std::vector<std::string>& names) {
        for (const Scope<Widget>& child : parent.m_Children) {
            if (child->m_IsRemoved)
                continue;

            names.push_back(child->m_Name);
            ListNames(*child, names);
        }
    }

    void Screen::ReportUnusedNext(const Widget& from, const std::string& name) {
        if (m_ReportedNames.insert({ name, from.m_Name }).second)
            LOG_ERR("[UI] SetNext on %s on %s leads left or right to %s, but these keys change a %s, so it is never used\n",
                    from.m_Name.c_str(), m_Name.c_str(), name.c_str(), std::string(from.m_TypeName).c_str());
    }

    // Once for each widget and name, because it is looked for at every key
    void Screen::ReportNoNext(const Widget& from, const std::string& name, const Widget* found) {
        if (!m_ReportedNames.insert({ name, from.m_Name }).second)
            return;

        if (found) {
            LOG_ERR("[UI] From %s on %s the next one should be %s, but a %s can't have the focus, so the nearest that way is taken\n",
                    from.m_Name.c_str(), m_Name.c_str(), name.c_str(), std::string(found->m_TypeName).c_str());
            return;
        }

        std::vector<std::string> names;
        ListNames(*this, names);
        LOG_ERR("[UI] From %s on %s the next one should be %s, which isn't there, so the nearest that way is taken. Did you mean %s?\n",
                from.m_Name.c_str(), m_Name.c_str(), name.c_str(), FindClosest(name, names).c_str());
    }

    // Once for each name and type, because a game may ask in every frame
    void Screen::ReportNotFound(const std::string& name, const Widget* found, std::string_view wantedType) {
        const std::string wanted(wantedType);
        if (!m_ReportedNames.insert({ name, wanted }).second)
            return;

        if (found) {
            LOG_ERR("[UI] %s on %s is a %s and not a %s, so this gives one that isn't shown\n", name.c_str(), m_Name.c_str(), std::string(found->m_TypeName).c_str(), wanted.c_str());
            return;
        }

        std::vector<std::string> names;
        ListNames(*this, names);
        if (names.empty())
            LOG_ERR("[UI] %s has no widgets, so there is no %s. This gives a %s that isn't shown\n", m_Name.c_str(), name.c_str(), wanted.c_str());
        else
            LOG_ERR("[UI] There is no %s on %s, so this gives a %s that isn't shown. Did you mean %s?\n", name.c_str(), m_Name.c_str(), wanted.c_str(), FindClosest(name, names).c_str());
    }
}
