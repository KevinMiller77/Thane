#pragma once

#include <concepts>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <Core/ThaneInternal.h>
#include <Utils/UsedNames.h>

#include "Panel.h"

namespace Thane {
    class Screen : public Panel {
    public:
        Screen();
        ~Screen() override;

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
        void Update();
        void LayOut(const Vec2f& sizeInUIPixels);

    private:
        static Widget* FindWidget(const Widget& parent, const std::string& name);
        static void ListNames(const Widget& parent, std::vector<std::string>& names);
        void ReportNotFound(const std::string& name, const Widget* found, std::string_view wantedType);

        UsedNames m_UsedNames;
        std::vector<Scope<Widget>> m_StandIns;
        std::set<std::pair<std::string, std::string>> m_ReportedNames;

        friend class Widget;
    };
}
