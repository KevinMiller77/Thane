#include "Toggle.h"

#include <functional>
#include <utility>

namespace Thane {
    namespace {
        class ToggleMark : public Widget {
        public:
            explicit ToggleMark(std::function<bool()> isOn) : m_IsOn(std::move(isOn)) {}

        protected:
            void OnDraw(const AABB2D& box) override {
                if (m_IsOn())
                    DrawPaint(GetLook().Fill, box);
            }

        private:
            std::function<bool()> m_IsOn;
        };
    }

    Toggle::Toggle(const Live<Thane::Text>& text) : RowWithText(text) {
        Spread = Thane::Spread::Between;
        Add<ToggleMark>([this] { return Value.Get(); });
    }

    // Without the script that answers for Value it keeps the last one, or it would show what nobody has heard of
    void Toggle::OnPress() {
        if (!Value.CanChange())
            return;

        const bool isOn = !Value.Get();
        Value.Change(isOn);
        OnChange(isOn);
    }
}
