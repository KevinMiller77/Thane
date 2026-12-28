#include <show_things.h>

#include <cmath>

#include <places.h>

using namespace Thane;

namespace Demo {
    void HearTouches::OnContactBegin(const Contact2D& contact) {
        m_Heard.push_back("blocks " + contact.Other.GetName());
    }

    void HearTouches::OnContactEnd(const Contact2D& contact) {
        m_Heard.push_back("lets go");
    }

    void HearTouches::OnOverlapBegin(const Contact2D& contact) {
        m_Heard.push_back((contact.AlreadyInside ? "already in " : "in ") + contact.Other.GetName());
    }

    void HearTouches::OnOverlapEnd(const Contact2D& contact) {
        m_Heard.push_back(contact.Other.IsValid() ? "out " + contact.Other.GetName() : "out, removed");
    }

    void RegisterShowThings() {
        RegisterTypes<HearTouches>();
    }

    bool IsNear(float value, float wanted, float by) {
        return std::abs(value - wanted) <= by;
    }

    bool IsNear(const Vec2f& value, const Vec2f& wanted, float by) {
        return IsNear(value.X, wanted.X, by) && IsNear(value.Y, wanted.Y, by);
    }

    void SetVelocity(const std::string& name, const Vec2f& velocity) {
        if (const Entity mover = FindByName(name))
            mover.GetComponent<MoverComponent2D>().Velocity = velocity;
    }

    std::vector<std::string> GetHeard(const std::string& name) {
        const Entity thing = FindByName(name);
        return thing && thing.GetScript<HearTouches>() ? thing.GetScript<HearTouches>()->GetHeard() : std::vector<std::string>();
    }

    bool HasHeard(const std::string& name, const std::vector<std::string>& wanted) {
        const std::vector<std::string> heard = GetHeard(name);
        if (heard == wanted)
            return true;

        std::string all;
        for (const std::string& one : heard)
            all += (all.empty() ? "" : ", ") + one;
        LOG_ERR("[Demo] %s heard: %s\n", name.c_str(), all.c_str());

        return false;
    }
}
