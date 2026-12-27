#include "RowWithText.h"

#include "Label.h"

namespace Thane {
    static constexpr float s_UsualGap = 12.0f;

    namespace {
        class RowText : public Label {};
    }

    RowWithText::RowWithText(const Live<Thane::Text>& text) : Text(text) {
        Gap = s_UsualGap;
        Align = Thane::Align::Center;
        Add<RowText>();
    }

    // Without words it takes no room, so a button can have only a picture. Not in OnUpdate, which a game may override without calling this one
    void RowWithText::UpdateParts() {
        if (RowText* label = FindPart<RowText>()) {
            label->Text = Text.Get();
            label->IsShown = Text.Get() != Thane::Text();
        }
    }
}
