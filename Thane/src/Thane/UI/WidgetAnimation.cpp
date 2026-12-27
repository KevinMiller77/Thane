#include "WidgetAnimation.h"

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#include "Screen.h"

namespace Thane {
    WidgetAnimation::WidgetAnimation(Widget& widget, const AnimateOptions& options, const Ref<ScriptOwner>& owner)
        : ValueAnimation(options, owner), m_Name(widget.GetName()) {
        if (!widget.m_Animated)
            widget.m_Animated = CreateRef<AnimatedWidget>(AnimatedWidget { &widget });

        m_Widget = widget.m_Animated;
    }

    // In the list of its screen, so it has the time of that and goes with it
    TimeHandle WidgetAnimation::Start(const Ref<WidgetAnimation>& animation) {
        if (!animation->CanStart())
            return {};

        return animation->m_Widget->Here->m_Screen->m_TimedCalls.Start(animation);
    }

    bool WidgetAnimation::CanStart() const {
        if (IsGone()) {
            LOG_ERR("[UI] AnimateValue is given %s, which isn't on a screen, so nothing is started\n", m_Name.c_str());
            return false;
        }

        return !WarnsAboutNoStart();
    }

    bool WidgetAnimation::WarnsAboutNoStart() const {
        if (HasStart())
            return false;

        LOG_ERR("[UI] AnimateValue is given a field of %s on %s that has no value yet, so nothing is started. Say where it begins: .From = ...\n", m_Name.c_str(), m_Widget->Here->m_Screen->GetName().c_str());
        return true;
    }

    bool WidgetAnimation::IsGone() const {
        return !m_Widget->Here || !m_Widget->Here->m_Screen;
    }

    std::string WidgetAnimation::GetTarget() const {
        return m_Name;
    }

    // One field has one animation, as with those of components. The old one ends without OnDone, and the new one goes on from where the value is
    bool WidgetAnimation::Begin() {
        if (IsGone() || WarnsAboutNoStart())
            return false;

        for (WidgetAnimation* animation : m_Widget->Animations) {
            if (animation->HasSameField(*this))
                animation->Stop();
        }

        m_Widget->Animations.push_back(this);
        ShowStart();

        return true;
    }

    void WidgetAnimation::LetGoOfFunctions() {
        ValueAnimation::LetGoOfFunctions();
        std::erase(m_Widget->Animations, this);
    }
}
