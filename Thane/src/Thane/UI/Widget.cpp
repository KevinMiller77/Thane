#include "Widget.h"

#include <utility>

#include "Screen.h"

namespace Thane {
    // Emptied first, because the destructor of a child may still use this list
    Widget::~Widget() {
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
        if (!m_Parent)
            return;

        m_IsRemoved = true;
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
        m_Screen = nullptr;

        for (const Scope<Widget>& child : m_Children)
            child->LeaveScreen();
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
}
