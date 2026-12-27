#include "HeldKey.h"

#include <utility>

#include <Actions/ActionEvent.h>
#include <Core/HeldSide.h>

#include "Widget.h"
#include "WidgetLink.h"

namespace Thane {
    struct HeldKeyState {
        KeyUse Use = KeyUse::NothingYet;
        WidgetLink For;

        HeldSide Side;
        float SteppedAt = 0.0f;
    };

    static HeldKeyState s_Held;

    // A stick counts from the point where it is clearly on one side, which can be long after it began to move. From there the delay counts too. A slider that changes goes on with the other side
    std::optional<Side> HeldKey::FindStep(const ActionEvent& move, std::optional<float> repeatDelay) {
        if (s_Held.Side.StepsTo(move.Axis2D)) {
            s_Held.SteppedAt = move.HeldTime;
            if (s_Held.Use != KeyUse::Changes)
                s_Held.Use = KeyUse::NothingYet;

            return s_Held.Side.Get();
        }

        const bool isRepeat = repeatDelay && move.Moment == ActionMoment::Triggered && move.HeldTime - s_Held.SteppedAt >= *repeatDelay;
        return isRepeat ? s_Held.Side.Get() : std::nullopt;
    }

    KeyUse HeldKey::GetUse() { return s_Held.Use; }
    bool HeldKey::Presses(const Widget& widget) { return s_Held.Use == KeyUse::Presses && s_Held.For == &widget; }

    void HeldKey::UseFor(KeyUse use, Widget* widget) {
        if (s_Held.Use != use || s_Held.For != widget)
            EndUse();

        s_Held.Use = use;
        s_Held.For = widget;
    }

    // It does nothing more until it is let go. A slider says once that it was released
    void HeldKey::EndUse() {
        const KeyUse use = std::exchange(s_Held.Use, KeyUse::NothingMore);
        if (Widget* widget = std::exchange(s_Held.For, nullptr); widget && use == KeyUse::Changes)
            widget->OnDragEnd();
    }

    // The widget it was for has gone, is off, or the focus is somewhere else
    void HeldKey::EndUnlessFor(const Widget* focused) {
        const bool isForWidget = s_Held.Use == KeyUse::Changes || s_Held.Use == KeyUse::Presses;
        if (isForWidget && (!focused || s_Held.For != focused))
            EndUse();
    }

    // An arrow and Accept can be held at once. The one that was pressed last says what they do
    void HeldKey::LetGoOfSide() {
        s_Held.Side = {};
        if (s_Held.Use == KeyUse::Presses)
            return;

        EndUse();
        s_Held.Use = KeyUse::NothingYet;
    }

    void HeldKey::LetGoOfPress() {
        if (s_Held.Use == KeyUse::Presses)
            EndUse();
    }

    void HeldKey::LetGo() {
        LetGoOfPress();
        LetGoOfSide();
    }
}
