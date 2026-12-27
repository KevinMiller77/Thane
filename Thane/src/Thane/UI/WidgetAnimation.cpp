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

    // Also one that never ran to its end, because what starts it was stopped meanwhile
    WidgetAnimation::~WidgetAnimation() {
        std::erase(m_Widget->Animations, this);
    }

    // Stands for an animation in the list of whoever started it, and ends it together with that one
    class EndOfWidgetAnimation : public ListedTask {
    public:
        explicit EndOfWidgetAnimation(const Ref<WidgetAnimation>& animation) : ListedTask(false, nullptr), m_Animation(animation) {}

        float GetProgress() const override { return m_Animation->GetProgress(); }
        float GetSecondsLeft() const override { return m_Animation->GetSecondsLeft(); }

        void AddTime(float seconds) override {}
        bool IsDue() const override { return false; }
        double GetPartOfFrame(float frameSeconds) const override { return 0.0; }
        void RunWhenDue() override {}

        void Stop() override {
            ListedTask::Stop();
            m_Animation->Stop();
        }

        void EndIfFunctionIsGone() override {
            if (!m_Animation->IsRunning())
                Stop();
        }

        void LetGoOfFunctions() override { m_Animation->LetGoOfFunctions(); }

    protected:
        void RunToEnd() override { m_Animation->Finish(); }

    private:
        Ref<WidgetAnimation> m_Animation;
    };

    // In the list of its screen, so it has the time of that and goes with it. It ends with who started it too
    TimeHandle WidgetAnimation::Start(TimedCalls& ofStarter, const Ref<WidgetAnimation>& animation) {
        if (animation->WarnsThatItIsGone())
            return {};

        const TimeHandle started = animation->m_Widget->Here->m_Screen->m_TimedCalls.Start(animation);
        if (started.IsRunning())
            ofStarter.Add(CreateRef<EndOfWidgetAnimation>(animation));

        return started;
    }

    // Those of its screen, also for a script, whose own calls have the speed of its entity
    std::optional<float> WidgetAnimation::GetFrameSeconds(std::optional<float> seconds, float appSeconds) const {
        return UsesAppTime() ? appSeconds : seconds;
    }

    // A function in a Live says where it begins, and is asked only here. It may close the screen
    bool WidgetAnimation::CanStart() const {
        if (!IsGone())
            AskForStart();

        return !WarnsThatItIsGone() && !WarnsAboutNoStart();
    }

    bool WidgetAnimation::WarnsThatItIsGone() const {
        if (IsGone())
            LOG_ERR("[UI] AnimateValue is given %s, which isn't on a screen, so nothing is started\n", m_Name.c_str());

        return IsGone();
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
