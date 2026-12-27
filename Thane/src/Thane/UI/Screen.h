#pragma once

#include <concepts>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <Core/ThaneInternal.h>
#include <Motion/TimedCalls.h>
#include <Utils/UsedNames.h>

#include "Panel.h"
#include "ScreenFocus.h"
#include "ScreenMotion.h"
#include "ScreenMouse.h"

namespace Thane {
    class NativeScript;
    class ScreenList;
    struct ClosingScreen;
    struct RecordedDrawing;

    class Screen : public Panel {
    public:
        AssetRef<UIStyle> Style;

        int Layer = 0;
        bool UsesAppTime = false;

        ScreenMotion Opening;
        ScreenMotion Closing;

        bool TakesFocus = false;
        OwnedFunction<void()> OnBack;

        Screen();
        ~Screen() override;

        void Close();

        template<std::derived_from<Widget> T>
        T& Get(const std::string& name) {
            static_assert(std::default_initializable<T>, "Get gives a stand-in when there is no widget with that name, so this type needs a constructor without arguments");

            Widget* found = FindWidget(*this, name);
            if (T* widget = dynamic_cast<T*>(found))
                return *widget;

            ReportNotFound(name, found, GetWidgetTypeName<T>());
            for (const Scope<Widget>& standIn : m_StandIns) {
                if (T* widget = dynamic_cast<T*>(standIn.get()))
                    return *widget;
            }

            m_StandIns.push_back(MakeWidget<T>());
            m_StandIns.back()->SetName({});

            return static_cast<T&>(*m_StandIns.back());
        }

    THANE_INTERNAL:
        bool IsOpen() const { return m_Screen != nullptr; }
        ScreenMouse& GetMouse() { return m_Mouse; }
        ScreenFocus& GetFocus() { return m_Focus; }
        void LetGo();
        void ShowNewFocus();

        void Update(float seconds) { Update(seconds, seconds); }
        void Update(float seconds, float appSeconds);
        void UpdateNew() { UpdateNewValues(); }
        void StandStill(float appSeconds);
        void LayOut(const Vec2f& sizeInUIPixels);
        void Draw(float realPixelsPerUIPixel);

    protected:
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Screen>(); }

    private:
        static Widget* FindWidget(const Widget& parent, const std::string& name);
        static void ListNames(const Widget& parent, std::vector<std::string>& names);
        void ReportNotFound(const std::string& name, const Widget* found, std::string_view wantedType);
        void ReportUnusedNext(const Widget& from, const std::string& name);
        void ReportNoNext(const Widget& from, const std::string& name, const Widget* found);

        void BeginFrame(float appSeconds);
        void BeginOpening();
        ScreenMotion GetOpeningNow() const;
        std::optional<ClosingScreen> FindClosing();
        void UpdateLooks();
        void CheckLookName(const Widget& widget, std::vector<Ref<UIStyle>> styles);

        ScreenList* m_List = nullptr;
        const NativeScript* m_Script = nullptr;
        std::string m_GivenName;
        uint64_t m_Order = 0;

        std::vector<Ref<UIStyle>> m_Styles;
        std::vector<uint64_t> m_StyleRevisions;
        uint64_t m_StyleChanges = 1;
        double m_LookSeconds = 0.0;
        uint64_t m_LastSeen = 0;
        std::set<std::string> m_ReportedLooks;

        bool m_NeedsAnotherLayout = false;
        std::optional<double> m_SecondsOpen;

        uint64_t m_DrawnIn = 0;
        ScreenMotion m_DrawnMotion;
        Ref<RecordedDrawing> m_Picture;

        TimedCalls m_TimedCalls;

        ScreenMouse m_Mouse { *this };
        ScreenFocus m_Focus { *this };

        UsedNames m_UsedNames;
        std::vector<Scope<Widget>> m_StandIns;
        std::set<std::pair<std::string, std::string>> m_ReportedNames;

        friend class ScreenFocus;
        friend class ScreenList;
        friend class ScreenMouse;
        friend class Widget;
        friend class WidgetAnimation;
    };
}
