#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Math/Math.h>

namespace Thane {
    class NativeScript;
    class Screen;
    enum class MouseHeldBy;

    class ScreenList {
    public:
        ScreenList() = default;

        ScreenList(const ScreenList&) = delete;
        ScreenList& operator=(const ScreenList&) = delete;

        Screen& Add(const std::string& name, const NativeScript* script = nullptr);
        Screen& AddNotShown(const std::string& name);

        void CloseThoseOf(const NativeScript& script);
        void DeleteClosed();
        void Clear();

        void Update(float seconds, float appSeconds, bool standsStill);
        void LayOut(const Vec2f& windowInRealPixels);
        void Draw() const;

        bool MoveMouse(const std::optional<Vec2f>& realPixelsFromTopLeft, bool isCovered, MouseHeldBy heldBy);
        bool PressMouse(MouseCode button);
        void ReleaseMouse(MouseCode button);
        bool TurnWheel(const Vec2f& wheel);
        void CancelPresses();
        void CancelPressesOf(const NativeScript& script);
        bool HoldsMouse() const;

        std::vector<Ref<Screen>> GetFromBack() const;
        std::vector<Ref<Screen>> GetFromFront() const;

    private:
        std::vector<Ref<Screen>> m_Screens;
        std::vector<Ref<Screen>> m_NotShown;

        Vec2f m_SizeInUIPixels;
        float m_RealPixelsPerUIPixel = 1.0f;
    };
}
