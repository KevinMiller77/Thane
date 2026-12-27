#pragma once

#include <concepts>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <Core/Ref.h>
#include <Utils/TypeName.h>

namespace Thane {
    class Screen;

    class Widget {
    public:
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
            Scope<T> made = CreateScope<T>(std::forward<Args>(args)...);
            made->m_TypeName = GetWidgetTypeName<T>();

            return made;
        }

        void AddChild(Scope<Widget> child);
        void JoinScreen(Screen& screen);
        void LeaveScreen();
        void DeleteRemoved();

        std::string m_Name;
        std::string_view m_TypeName;

        Widget* m_Parent = nullptr;
        Screen* m_Screen = nullptr;
        std::vector<Scope<Widget>> m_Children;
        bool m_IsRemoved = false;

        friend class Screen;
    };
}
