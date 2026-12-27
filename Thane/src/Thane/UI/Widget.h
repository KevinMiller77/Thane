#pragma once

#include <concepts>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <Core/Ref.h>
#include <Utils/Fields.h>
#include <Utils/TypeName.h>

#include "Live.h"

namespace Thane {
    class Screen;

    class Widget {
    public:
        Live<bool> IsShown = true;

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

    private:
        template<typename T>
        static consteval std::string_view GetWidgetTypeName() {
            std::string_view name = GetCompilerTypeName<T>();
            name = name.substr(0, name.find('<'));

            return name.substr(name.rfind(':') + 1);
        }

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

        void UpdateValues();

        std::string m_Name;
        std::string_view m_TypeName;
        void (*m_UpdateListedValues)(Widget&) = nullptr;

        Widget* m_Parent = nullptr;
        Screen* m_Screen = nullptr;
        std::vector<Scope<Widget>> m_Children;
        bool m_IsRemoved = false;

        friend class Screen;
    };
}
