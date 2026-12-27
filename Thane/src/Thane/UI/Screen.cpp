#include "Screen.h"

#include <Core/ThaneCommon.h>
#include <Debugging/Instrumentor.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    Str( Screen );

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

    void Screen::Update() {
        THN_PROFILE_FUNCTION();
        DeleteRemoved();
        for (const Scope<Widget>& standIn : m_StandIns)
            standIn->DeleteRemoved();

        UpdateValues();
    }

    void Screen::LayOut(const Vec2f& sizeInUIPixels) {
        THN_PROFILE_FUNCTION();
        m_Box = AABB2D { Vec2f(), sizeInUIPixels }.GetMoved(Offset);
        PlaceChildren(GetBoxInside(m_Box));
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
