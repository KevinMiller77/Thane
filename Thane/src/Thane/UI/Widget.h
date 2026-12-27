#pragma once

#include <array>
#include <concepts>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Math/AABB2D.h>
#include <Scene/OwnedFunction.h>
#include <Utils/Fields.h>
#include <Utils/TypeName.h>

#include "Live.h"
#include "LivePaint.h"
#include "LookMotion.h"
#include "Place.h"
#include "Side.h"
#include "Size.h"
#include "UIStyle.h"

namespace Thane {
    class Screen;
    struct LinkedWidget;
    class WidgetAnimation;
    struct AnimatedWidget;

    class Widget {
    public:
        Size Width = Size::Content();
        Size Height = Size::Content();

        float MinWidth = 0.0f;
        float MaxWidth = std::numeric_limits<float>::infinity();
        float MinHeight = 0.0f;
        float MaxHeight = std::numeric_limits<float>::infinity();

        Thane::Place Place = Thane::Place::TopLeft;
        Vec2f Offset;

        std::string Style;
        LivePaint Back;
        std::optional<Vec2f> Padding;
        float Opacity = 1.0f;

        Live<bool> IsShown = true;
        Live<bool> IsEnabled = true;

        bool StartsFocused = false;
        bool CanFocusWhenOff = false;
        bool GoesAround = false;

        OwnedFunction<void(bool)> OnHover;
        OwnedFunction<void(MouseCode)> OnOtherClick;

        Widget() = default;
        virtual ~Widget();

        Widget(const Widget&) = delete;
        Widget& operator=(const Widget&) = delete;

        template<std::derived_from<Widget> T, typename... Args>
        T& Add(Args&&... args) {
            Scope<T> made = MakeWidget<T>(std::forward<Args>(args)...);
            T& widget = *made;
            AddChild(std::move(made));

            return widget;
        }

        void Remove();
        void Clear();

        const std::string& SetName(const std::string& name);
        const std::string& GetName() const { return m_Name; }

        void SetNext(Side side, const std::string& name) { m_Next[side] = name; }

        const AABB2D& GetBox() const { return m_Box; }

    protected:
        static constexpr int X = 0;
        static constexpr int Y = 1;

        virtual Vec2f GetContentSize(const Vec2f& room) const;
        virtual void PlaceChildren(const AABB2D& box);
        virtual void OnUpdate(float seconds) {}
        virtual void OnDraw(const AABB2D& box) {}

        virtual Size GetWantedSize(int axis) const { return axis == X ? Width : Height; }
        virtual bool HasRoomToFill(int axis) const { return m_HasGivenSize[axis]; }
        virtual bool HasRoomToFill(const Widget& child, int axis) const { return HasRoomToFill(axis); }

        std::vector<Widget*> GetChildren() const;
        std::vector<Widget*> GetShownChildren() const;
        Size GetUsableSize(const Widget& child, int axis) const;
        Vec2f MeasureChild(const Widget& child, const Vec2f& room) const;
        void PlaceChild(Widget& child, const AABB2D& box);

        Vec2f GetPadding() const { return Padding ? *Padding : m_Look.Padding.value_or(Vec2f()); }
        static float GetSmallest(const Widget& widget, int axis) { return axis == X ? widget.MinWidth : widget.MinHeight; }
        static float GetLargest(const Widget& widget, int axis) { return axis == X ? widget.MaxWidth : widget.MaxHeight; }

        const Widget* GetParent() const { return m_Parent; }
        const LookPart& GetLook() const { return m_Look; }
        uint64_t GetFrame() const;
        static void DrawPaint(const Paint& paint, const AABB2D& box, const std::optional<AABB2D>& shown = std::nullopt);
        AABB2D MoveToRealPixels(const AABB2D& box) const;
        void PlaySoundOf(LookPart Look::* state) const;

        template<typename T>
        static consteval std::string_view GetWidgetTypeName() {
            std::string_view name = GetCompilerTypeName<T>();
            name = name.substr(0, name.find('<'));

            return name.substr(name.rfind(':') + 1);
        }

        virtual std::string_view GetEngineTypeName() const { return {}; }

        virtual bool CanFocus() const { return false; }
        virtual bool CanPress() const { return CanFocus(); }
        virtual bool KeepsMouse() const { return false; }
        virtual bool IsChosen() const { return false; }

        virtual void OnPress() {}
        virtual bool OnDrag(const Vec2f& place) { return false; }
        virtual void OnDragEnd() {}
        virtual bool OnMove(Side side) { return false; }
        virtual bool ChangesSideways() const { return false; }

    private:
        struct LookState {
            bool IsEnabled = true;
            bool IsPressed = false;
            bool IsFocused = false;
            bool IsChosen = false;

            bool operator==(const LookState& other) const = default;
            std::vector<LookPart Look::*> ListParts() const;
        };

        virtual void UpdateParts() {}
        virtual void UpdateInTime(float seconds) {}
        virtual const AABB2D* FindCut(const Widget& child) const { return nullptr; }
        virtual bool LetsTextLookAroundWin() const { return false; }

        template<typename T, typename... Args>
        static Scope<T> MakeWidget(Args&&... args) {
            LiveFinder finder;
            Scope<T> made = CreateScope<T>(std::forward<Args>(args)...);
            made->m_TypeName = GetWidgetTypeName<T>();
            made->m_UpdateListedValues = &UpdateListedValues<T>;

            static bool s_HasReported = false;
            if (!s_HasReported && CountOwnValues(finder, made.get(), sizeof(T)) > CountListedValues(*made)) {
                s_HasReported = true;
                made->LogUnlistedValue();
            }

            return made;
        }

        template<typename T, typename Visit>
        static void VisitListedValues(T& widget, Visit&& visit) {
            auto visitOne = [&]<typename Field>(Field& field) {
                if constexpr (IsLive<Field>)
                    visit(field);
                else if constexpr (std::same_as<Field, LivePaint>)
                    field.VisitValues(visit);
            };

            if constexpr (FieldAccess::ListsFields<T>() || FieldAccess::OnlyBaseListsFields<T>())
                std::apply([&](auto&... fields) { (visitOne(fields), ...); }, FieldAccess::GetListed(widget));
        }

        template<typename T>
        static size_t CountListedValues(T& widget) {
            size_t count = 0;
            VisitListedValues(widget, [&](auto&) { count++; });

            return count;
        }

        template<typename T>
        static void UpdateListedValues(Widget& widget) {
            VisitListedValues(static_cast<T&>(widget), [&](auto& value) {
                if (widget.m_Screen)
                    value.Update();
            });
        }

        static size_t CountOwnValues(const LiveFinder& finder, const Widget* widget, size_t bytes);
        void LogUnlistedValue() const;

        void AddChild(Scope<Widget> child);
        void JoinScreen(Screen& screen);
        void LeaveScreen();
        void DeleteRemoved();
        void EmptyLinks();
        void TakeLinks(Widget& from);

        void AskForParts();
        void UpdateValues(float seconds);
        void UpdateNewValues();
        std::vector<std::string> ListLookNames() const;
        bool IsUsable() const;
        bool IsSeen() const;
        std::vector<Widget*> GetSeenChildren() const;
        LookState FindLookState() const;
        LookPart FindLook(const std::vector<Ref<UIStyle>>& styles, const LookState& state) const;
        LookTiming FindLookTiming(const std::vector<Ref<UIStyle>>& styles) const;
        void UpdateLook(const std::vector<Ref<UIStyle>>& styles);
        void ChangeLook(const std::vector<Ref<UIStyle>>& styles, bool isAtOnce);
        void ShowLookMotion();
        bool WasSeen() const;
        void Draw(float parentOpacity, float realPixelsPerUIPixel);

        void TellGivenSizes(const Widget& child) const;
        void WarnNoRoomToFill(Widget& child, int axis) const;

        Vec2f GetRoomInside(const Vec2f& room) const;
        AABB2D GetBoxInside(const AABB2D& box) const;
        AABB2D GetDrawnBoxInside(const AABB2D& drawnBox) const;
        Vec2f MeasureContent(const Vec2f& room) const;
        Vec2f FindSize(const Vec2f& room) const;
        float FindHeightFor(float width, float room) const;
        float LimitSize(int axis, float size) const;

        std::string m_Name;
        std::string_view m_TypeName;
        void (*m_UpdateListedValues)(Widget&) = nullptr;

        Widget* m_Parent = nullptr;
        Screen* m_Screen = nullptr;
        std::vector<Scope<Widget>> m_Children;
        bool m_IsRemoved = false;
        Ref<LinkedWidget> m_Linked;
        Ref<AnimatedWidget> m_Animated;

        std::map<Side, std::string> m_Next;

        bool m_IsNew = true;
        bool m_HasValues = false;
        bool m_NeedsParts = false;

        LookPart m_Look;
        std::string m_LookName;
        LookState m_LookState;
        Scope<LookMotion> m_LookMotion;
        uint64_t m_LookChanges = 0;
        uint64_t m_ParentLookChanges = 0;
        uint64_t m_StyleChanges = 0;

        mutable std::array<bool, 2> m_HasGivenSize = { true, true };
        std::array<bool, 2> m_HasWarnedAboutFill = { false, false };
        AABB2D m_Box;
        uint64_t m_PlacedIn = 0;
        uint64_t m_PlacedSince = 0;
        float m_RealPixelsPerUIPixel = 1.0f;

        friend class Grid;
        friend class HeldKey;
        friend class Label;
        friend class List;
        friend class Screen;
        friend class ScreenFocus;
        friend class ScreenMouse;
        friend class Slider;
        friend class WidgetAnimation;
        friend class WidgetLink;
    };
}
