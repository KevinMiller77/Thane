#include "Widget.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Graphics/Renderer2D.h>
#include <Utils/Logging.h>

#include "HeldKey.h"
#include "Screen.h"
#include "UISounds.h"
#include "WidgetAnimation.h"
#include "WidgetLink.h"

namespace Thane {
    Str( Width   );
    Str( Height  );
    Str( Picture );

    // Emptied first, because the destructor of a child may still use this list
    Widget::~Widget() {
        EmptyLinks();
        if (m_Animated)
            m_Animated->Here = nullptr;

        const std::vector<Scope<Widget>> deleted = std::move(m_Children);
    }

    void Widget::AddChild(Scope<Widget> child) {
        Widget& added = *child;
        added.m_Parent = this;
        m_Children.push_back(std::move(child));

        if (m_Screen)
            added.JoinScreen(*m_Screen);
        else
            added.SetName(added.m_Name);
    }

    // Others may still use it in this frame, so the screen deletes it at its next update
    void Widget::Remove() {
        m_IsRemoved = m_Parent != nullptr;
        LeaveScreen();
    }

    void Widget::Clear() {
        for (const Scope<Widget>& child : m_Children)
            child->Remove();
    }

    // Gives the name back, because it gets a number if the screen has it already
    const std::string& Widget::SetName(const std::string& name) {
        if (!m_Screen || m_Screen == this) {
            m_Name = name.empty() ? std::string(m_TypeName) : name;
            return m_Name;
        }

        UsedNames& used = m_Screen->m_UsedNames;
        used.Remove(m_Name);
        m_Name = used.FindFree(name, std::string(m_TypeName));
        used.Add(m_Name);

        return m_Name;
    }

    void Widget::JoinScreen(Screen& screen) {
        const std::string name = std::exchange(m_Name, std::string());
        m_Screen = &screen;
        SetName(name);

        for (const Scope<Widget>& child : m_Children) {
            if (!child->m_IsRemoved)
                child->JoinScreen(screen);
        }
    }

    void Widget::LeaveScreen() {
        if (!m_Screen)
            return;

        m_Screen->m_UsedNames.Remove(m_Name);
        m_Screen->m_Mouse.Forget(*this);
        EmptyLinks();
        m_Screen = nullptr;

        for (const Scope<Widget>& child : m_Children)
            child->LeaveScreen();
    }

    void Widget::EmptyLinks() {
        if (const Ref<LinkedWidget> linked = std::exchange(m_Linked, nullptr))
            linked->Here = nullptr;
    }

    // For the one that takes the place of another. Who has the focus or is pressed stays that
    void Widget::TakeLinks(Widget& from) {
        m_Linked = std::exchange(from.m_Linked, nullptr);
        if (m_Linked)
            m_Linked->Here = this;
    }

    // The list is whole again before a destructor runs, because that may use it or add to it
    void Widget::DeleteRemoved() {
        std::vector<Scope<Widget>> removed;
        for (Scope<Widget>& child : m_Children) {
            if (child->m_IsRemoved)
                removed.push_back(std::move(child));
        }

        std::erase(m_Children, nullptr);
        removed.clear();

        for (size_t i = 0; i < m_Children.size(); i++)
            m_Children[i]->DeleteRemoved();
    }

    // Those that every widget has aren't counted, because nobody lists them
    size_t Widget::CountOwnValues(const LiveFinder& finder, const Widget* widget, size_t bytes) {
        const char* start = reinterpret_cast<const char*>(widget);
        const std::vector<const void*>& found = finder.GetFound();

        return std::count_if(found.begin(), found.end(), [&](const void* live) {
            const char* place = static_cast<const char*>(live);
            return place >= start + sizeof(Widget) && place < start + bytes;
        });
    }

    void Widget::LogUnlistedValue() const {
        LOG_ERR("[UI] %s has a Live value that isn't in its Fields( ... ), so a function in it is never asked. List all of them there, also those of the class it is made from\n", std::string(m_TypeName).c_str());
    }

    // For one that knows only after a layout what it needs. The screen is then laid out once more in this frame
    void Widget::AskForParts() {
        m_NeedsParts = true;
        if (m_Screen)
            m_Screen->m_NeedsAnotherLayout = true;
    }

    // By index, because a function that is asked here may add widgets. It may also remove this one
    void Widget::UpdateValues(float seconds) {
        m_IsNew = false;
        IsShown.Update();
        if (!IsShown.Get() || !m_Screen)
            return;

        m_HasValues = true;
        auto update = [this](auto& value) {
            if (m_Screen)
                value.Update();
        };
        update(IsEnabled);
        Back.VisitValues(update);

        if (m_UpdateListedValues)
            m_UpdateListedValues(*this);
        if (m_Screen)
            OnUpdate(seconds);
        if (m_Screen)
            UpdateInTime(seconds);
        m_NeedsParts = false;
        if (m_Screen)
            UpdateParts();

        for (size_t i = 0; i < m_Children.size() && m_Screen; i++) {
            if (!m_Children[i]->m_IsRemoved)
                m_Children[i]->UpdateValues(seconds);
        }
    }

    // What was added or shown for the first time since the last update is asked once, also in a pause, or it would be seen empty
    void Widget::UpdateNewValues() {
        const bool isFirstShown = IsShown.Get() && !m_HasValues;
        if (m_IsNew || isFirstShown) {
            UpdateValues(0.0f);
            return;
        }

        if (!IsShown.Get())
            return;
        if (std::exchange(m_NeedsParts, false))
            UpdateParts();

        for (size_t i = 0; i < m_Children.size() && m_Screen; i++) {
            if (!m_Children[i]->m_IsRemoved)
                m_Children[i]->UpdateNewValues();
        }
    }

    // Several can be true at once, such as pointing at a tab that is chosen. The first one wins
    std::vector<LookPart Look::*> Widget::LookState::ListParts() const {
        std::vector<LookPart Look::*> parts;
        if (!IsEnabled)
            parts.push_back(&Look::Disabled);
        if (IsPressed)
            parts.push_back(&Look::Pressed);
        if (IsFocused)
            parts.push_back(&Look::Focused);
        if (IsChosen)
            parts.push_back(&Look::Chosen);

        return parts;
    }

    // What the game has just turned off counts at once, also before its look has changed
    bool Widget::IsUsable() const {
        for (const Widget* around = this; around; around = around->m_Parent) {
            if (!around->m_Screen || !around->IsShown.Get() || !around->IsEnabled.Get())
                return false;
        }

        return true;
    }

    // For drawing, the mouse and keys alike. One that was added or shown after the last layout has no place yet. Whether the one around it is seen, that one says
    bool Widget::IsSeen() const {
        const bool isPlaced = m_PlacedIn > 0 && (!m_Parent || m_PlacedIn == m_Parent->m_PlacedIn);
        return isPlaced && !m_IsRemoved && IsShown.Get() && Opacity > 0.0f;
    }

    // Who is off turns off all that is in it. What can't have the focus itself is a part of the widget around it, and has its states
    Widget::LookState Widget::FindLookState() const {
        const LookState around = m_Parent ? m_Parent->m_LookState : LookState();
        const bool isPart = !CanFocus();

        LookState state;
        state.IsEnabled = around.IsEnabled && IsEnabled.Get();
        state.IsPressed = m_Screen->m_Mouse.IsPressed(*this) || HeldKey::Presses(*this) || (isPart && around.IsPressed);
        state.IsFocused = m_Screen->m_Focus.IsHighlighted(*this) || (isPart && around.IsFocused);
        state.IsChosen = IsChosen() || (isPart && around.IsChosen);

        return state;
    }

    // The one in Style first, then that of its type, then that of the engine's widget it is made from
    std::vector<std::string> Widget::ListLookNames() const {
        std::vector<std::string> names = UIStyle::ListNames(Style);
        names.push_back(std::string(m_TypeName));
        names.push_back(std::string(GetEngineTypeName()));

        return names;
    }

    // Nothing once the widget was removed, for example in its own OnMove
    void Widget::PlaySoundOf(LookPart Look::* state) const {
        if (!m_Screen)
            return;

        const auto play = state == &Look::Focused ? UISounds::PlayForFocus : UISounds::Play;
        play(UIStyle::CombineWithEngineStyle(m_Screen->m_Styles, ListLookNames(), { state }).Sound);
    }

    // A sprite in Fill that is off gets the color of a Picture that is off, unless its own look says one for that
    static void DimFill(LookPart& look, const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names, std::vector<LookPart Look::*> states) {
        if (!look.Fill.Sprite.Get())
            return;

        const std::optional<Vec4f> dim = UIStyle::CombineWithEngineStyle(styles, { Str::Picture }, { &Look::Disabled }).Fill.Color;
        std::erase(states, &Look::Disabled);
        const Paint usual = UIStyle::CombineWithEngineStyle(styles, names, states).Fill;
        const bool hasOwn = usual.Color != look.Fill.Color || usual.Sprite.Get() != look.Fill.Sprite.Get();
        if (dim && !hasOwn)
            look.Fill.Color = look.Fill.Color.value_or(Vec4f(1.0f)) * *dim;
    }

    // What says nothing about text takes it from the widget around it. While that goes over, it is the text it will have, as this one goes over too
    LookPart Widget::FindLook(const std::vector<Ref<UIStyle>>& styles, const LookState& state) const {
        const std::vector<LookPart Look::*> states = state.ListParts();
        std::vector<std::string> names = ListLookNames();

        LookPart look = UIStyle::CombineWithEngineStyle(styles, names, states);
        if (!state.IsEnabled)
            DimFill(look, styles, names, states);
        if (!m_Parent)
            return look;

        LookPart text = look;
        if (LetsTextLookAroundWin()) {
            names = UIStyle::ListNames(Style);
            if (Style != GetEngineTypeName())
                std::erase(names, std::string(GetEngineTypeName()));
            if (m_TypeName != GetEngineTypeName())
                names.push_back(std::string(m_TypeName));
            text = UIStyle::CombineWithEngineStyle(styles, names, states);
        }
        text.TakeMissingTextFrom(m_Parent->m_LookMotion ? m_Parent->m_LookMotion->GetGoal() : m_Parent->m_Look);
        text.TakeMissingTextFrom(look);

        look.Font = text.Font;
        look.TextSize = text.TextSize;
        look.TextColor = text.TextColor;

        return look;
    }

    // In the picture of the last frame. What was added or shown since then has no look to come from
    bool Widget::WasSeen() const {
        const uint64_t lastSeen = m_Screen->m_LastSeen;
        return lastSeen > 0 && m_PlacedIn == m_Screen->m_PlacedIn && m_PlacedSince <= lastSeen;
    }

    // A part goes over together with the widget around it, unless its own look says otherwise
    LookTiming Widget::FindLookTiming(const std::vector<Ref<UIStyle>>& styles) const {
        const std::vector<std::string> names = ListLookNames();
        LookTiming timing = UIStyle::FindTiming(styles, names);
        timing.TakeMissingFrom(UIStyle::FindTiming({ UIStyle::GetEngineStyle() }, names));
        if (m_Parent && !CanFocus())
            timing.TakeMissingFrom(m_Parent->FindLookTiming(styles));

        return timing;
    }

    // Its own state begins a new way, from what is seen now, and so does the widget around it, whose text it can have
    void Widget::ChangeLook(const std::vector<Ref<UIStyle>>& styles, bool isAtOnce) {
        const LookState state = FindLookState();
        const bool followsAround = m_Parent && m_Parent->m_LookMotion;
        if (isAtOnce || !WasSeen()) {
            m_LookMotion = nullptr;
        } else if (m_LookState != state || followsAround) {
            LookTiming timing = FindLookTiming(styles);
            if (followsAround)
                timing.TakeMissingFrom(m_Parent->FindLookTiming(styles));

            const float seconds = timing.Seconds.value_or(0.0f);
            m_LookMotion = seconds > 0.0f ? CreateScope<LookMotion>(m_Look, m_Screen->m_LookSeconds, seconds, timing.Ease.value_or(Ease())) : nullptr;
        }

        m_LookState = state;
        m_LookChanges++;

        const LookPart look = FindLook(styles, state);
        if (m_LookMotion)
            m_LookMotion->SetGoal(look);
        else
            m_Look = look;
    }

    // Its last value is the look itself, also when the ease ends somewhere else
    void Widget::ShowLookMotion() {
        const double now = m_Screen->m_LookSeconds;
        m_Look = m_LookMotion->GetShown(now);
        if (m_LookMotion->IsOver(now))
            m_LookMotion = nullptr;
    }

    // A look is only put together again when something about it has changed
    void Widget::UpdateLook(const std::vector<Ref<UIStyle>>& styles) {
        const uint64_t parentLookChanges = m_Parent ? m_Parent->m_LookChanges : 0;
        const bool hasOtherStyle = m_StyleChanges != m_Screen->m_StyleChanges || m_LookName != Style;
        if (hasOtherStyle)
            m_Screen->CheckLookName(*this, styles);

        const bool isSame = !hasOtherStyle && m_LookState == FindLookState() && m_ParentLookChanges == parentLookChanges;
        m_StyleChanges = m_Screen->m_StyleChanges;
        m_LookName = Style;
        m_ParentLookChanges = parentLookChanges;
        if (!isSame)
            ChangeLook(styles, hasOtherStyle);
        if (m_LookMotion)
            ShowLookMotion();

        for (Widget* child : GetShownChildren())
            child->UpdateLook(styles);
    }

    // An edge between two real pixels would be blurred. What is thinner than one of them still gets one, or it would be gone in a small window
    AABB2D Widget::MoveToRealPixels(const AABB2D& box) const {
        AABB2D moved;
        for (int axis : { X, Y }) {
            const float start = std::round(box.Min[axis] * m_RealPixelsPerUIPixel);
            const float end = std::round(box.Max[axis] * m_RealPixelsPerUIPixel);
            const float thinnest = box.Max[axis] > box.Min[axis] ? 1.0f : 0.0f;

            moved.Min[axis] = start / m_RealPixelsPerUIPixel;
            moved.Max[axis] = std::max(end, start + thinnest) / m_RealPixelsPerUIPixel;
        }

        return moved;
    }

    // The padding is as many whole real pixels on one side as on the other, or a frame would be uneven
    AABB2D Widget::GetDrawnBoxInside(const AABB2D& drawnBox) const {
        const Vec2f padding = GetPadding(), size = m_Box.GetSize();

        AABB2D inside;
        for (int axis : { X, Y }) {
            const float drawnSize = std::round((drawnBox.Max[axis] - drawnBox.Min[axis]) * m_RealPixelsPerUIPixel);
            const float drawnPadding = std::max(std::round(padding[axis] * m_RealPixelsPerUIPixel), padding[axis] > 0.0f ? 1.0f : 0.0f);
            const float thinnest = size[axis] > padding[axis] * 2.0f ? 1.0f : 0.0f;

            const float insideSize = std::max(drawnSize - drawnPadding * 2.0f, thinnest);
            const float start = drawnBox.Min[axis] + std::floor((drawnSize - insideSize) * 0.5f) / m_RealPixelsPerUIPixel;
            inside.Min[axis] = start;
            inside.Max[axis] = start + insideSize / m_RealPixelsPerUIPixel;
        }

        return inside;
    }

    void Widget::DrawPaint(const Paint& paint, const AABB2D& box, const std::optional<AABB2D>& shown) {
        const Vec4f color = paint.Color.value_or(Vec4f(1.0f));
        if (paint.Sprite.Get()) {
            Renderer2D::DrawSprite(paint.Sprite.Get(), box, { color, paint.PixelSize.value_or(1.0f), shown });
            return;
        }

        const AABB2D area = shown ? box.GetSharedPart(*shown) : box;
        const Vec2f middle = (area.Min + area.Max) * 0.5f, size = area.GetSize();
        if (paint.Color && size.X > 0.0f && size.Y > 0.0f)
            Renderer2D::DrawQuad(middle, { size.X, size.Y, 1.0f }, Vec3f(), color);
    }

    // Behind first, then the widget itself, then what is in it. OnDraw can add, show or remove others
    void Widget::Draw(float parentOpacity, float realPixelsPerUIPixel) {
        if (!IsSeen())
            return;

        const float opacity = parentOpacity * std::min(Opacity, 1.0f);
        m_RealPixelsPerUIPixel = realPixelsPerUIPixel;
        const AABB2D box = MoveToRealPixels(m_Box);
        Renderer2D::SetOpacity(opacity);
        DrawPaint(Back.GetOver(m_Look.Back), box);
        OnDraw(GetDrawnBoxInside(box));
        Renderer2D::DrawWaitingLines();

        const AABB2D* cut = nullptr;
        for (Widget* child : GetSeenChildren()) {
            if (const AABB2D* wanted = FindCut(*child); wanted != cut) {
                if (cut)
                    Renderer2D::PopClip();
                if (wanted)
                    Renderer2D::PushClip(MoveToRealPixels(*wanted));
                cut = wanted;
            }
            child->Draw(opacity, realPixelsPerUIPixel);
        }

        if (cut)
            Renderer2D::PopClip();
    }

    std::vector<Widget*> Widget::GetChildren() const {
        std::vector<Widget*> children;
        for (const Scope<Widget>& child : m_Children) {
            if (!child->m_IsRemoved)
                children.push_back(child.get());
        }

        return children;
    }

    std::vector<Widget*> Widget::GetShownChildren() const {
        std::vector<Widget*> shown = GetChildren();
        std::erase_if(shown, [](const Widget* child) { return !child->IsShown.Get(); });

        return shown;
    }

    std::vector<Widget*> Widget::GetSeenChildren() const {
        std::vector<Widget*> seen = GetChildren();
        std::erase_if(seen, [](const Widget* child) { return !child->IsSeen(); });

        return seen;
    }

    // Without room to fill, a child is as big as its content
    Size Widget::GetUsableSize(const Widget& child, int axis) const {
        const Size wanted = child.GetWantedSize(axis);
        return wanted.Kind == SizeKind::Fill && !HasRoomToFill(child, axis) ? Size::Content() : wanted;
    }

    void Widget::TellGivenSizes(const Widget& child) const {
        for (int axis : { X, Y })
            child.m_HasGivenSize[axis] = GetUsableSize(child, axis).Kind != SizeKind::Content;
    }

    Vec2f Widget::MeasureChild(const Widget& child, const Vec2f& room) const {
        TellGivenSizes(child);
        return child.FindSize(room);
    }

    // Another number each time its screen is laid out
    uint64_t Widget::GetFrame() const {
        return m_Screen ? m_Screen->m_PlacedIn : 0;
    }

    float Widget::LimitSize(int axis, float size) const {
        return std::max({ std::min(size, GetLargest(*this, axis)), GetSmallest(*this, axis), 0.0f });
    }

    Vec2f Widget::GetRoomInside(const Vec2f& room) const {
        const Vec2f inside = room - GetPadding() * 2.0f;
        return { std::max(inside.X, 0.0f), std::max(inside.Y, 0.0f) };
    }

    AABB2D Widget::GetBoxInside(const AABB2D& box) const {
        return PlaceInBox(box, GetRoomInside(box.GetSize()), Place::Center);
    }

    // At least as big as its look says, and with its padding, which GetContentSize never sees
    Vec2f Widget::MeasureContent(const Vec2f& room) const {
        const Vec2f content = GetContentSize(GetRoomInside(room));
        const Vec2f smallest = m_Look.Size.value_or(Vec2f());

        return Vec2f(std::max(content.X, smallest.X), std::max(content.Y, smallest.Y)) + GetPadding() * 2.0f;
    }

    Vec2f Widget::FindSize(const Vec2f& room) const {
        Vec2f size;
        for (int axis : { X, Y }) {
            const Size wanted = GetWantedSize(axis);
            size[axis] = LimitSize(axis, wanted.Kind == SizeKind::Pixels ? wanted.Amount : room[axis]);
        }

        if (m_HasGivenSize[X] && m_HasGivenSize[Y])
            return size;

        const Vec2f usable = size;
        const Vec2f content = MeasureContent(usable);
        for (int axis : { X, Y }) {
            if (!m_HasGivenSize[axis])
                size[axis] = LimitSize(axis, content[axis]);
        }

        const bool isWidthNew = MinWidth > 0.0f || size.X > usable.X;
        if (!m_HasGivenSize[X] && !m_HasGivenSize[Y] && isWidthNew)
            size.Y = FindHeightFor(size.X, usable.Y);

        return size;
    }

    // A smallest width is room to fill, as in PlaceChild. Without one, the content only gets a wider room
    float Widget::FindHeightFor(float width, float room) const {
        m_HasGivenSize[X] = MinWidth > 0.0f;
        const float height = MeasureContent({ width, room }).Y;
        m_HasGivenSize[X] = false;

        return LimitSize(Y, height);
    }

    Vec2f Widget::GetContentSize(const Vec2f& room) const {
        Vec2f content;
        for (const Widget* child : GetShownChildren()) {
            const Vec2f size = MeasureChild(*child, room);
            content = { std::max(content.X, size.X), std::max(content.Y, size.Y) };
        }

        return content;
    }

    void Widget::PlaceChildren(const AABB2D& box) {
        for (Widget* child : GetShownChildren())
            PlaceChild(*child, PlaceInBox(box, MeasureChild(*child, box.Max - box.Min), child->Place));
    }

    // At this point the size of the child is known, so its smallest size is room for its own children too
    void Widget::PlaceChild(Widget& child, const AABB2D& box) {
        TellGivenSizes(child);
        for (int axis : { X, Y }) {
            child.m_HasGivenSize[axis] |= GetSmallest(child, axis) > 0.0f;
            WarnNoRoomToFill(child, axis);
        }

        const bool wasJustPlaced = child.m_PlacedIn == m_PlacedIn || child.m_PlacedIn + 1 == m_PlacedIn;
        if (!wasJustPlaced)
            child.m_PlacedSince = m_PlacedIn;

        child.m_PlacedIn = m_PlacedIn;
        child.m_Box = box.GetMoved(child.Offset);
        child.PlaceChildren(child.GetBoxInside(child.m_Box));
    }

    // Only the outermost one is named, because with room for that one the ones in it have room too
    void Widget::WarnNoRoomToFill(Widget& child, int axis) const {
        const bool hasRoom = child.GetWantedSize(axis).Kind != SizeKind::Fill || HasRoomToFill(child, axis);
        if (hasRoom || GetWantedSize(axis).Kind == SizeKind::Fill || child.m_HasWarnedAboutFill[axis])
            return;

        child.m_HasWarnedAboutFill[axis] = true;
        LOG_WRN("[UI] %s wants all the room that is left, but %s has no %s of its own. Give it a number or Fill\n",
            child.m_Name.c_str(), m_Name.c_str(), axis == X ? Str::Width : Str::Height);
    }
}
