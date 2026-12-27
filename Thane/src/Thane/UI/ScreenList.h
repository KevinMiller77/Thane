#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>

namespace Thane {
    class Screen;

    class ScreenList {
    public:
        ScreenList() = default;

        ScreenList(const ScreenList&) = delete;
        ScreenList& operator=(const ScreenList&) = delete;

        Screen& Add(const std::string& name);
        Screen& AddNotShown(const std::string& name);
        void Clear();

        void Update(float seconds, float appSeconds, bool standsStill);
        void LayOut(const Vec2f& windowInRealPixels);
        void Draw() const;

        std::vector<Ref<Screen>> GetFromBack() const;

    private:
        void DeleteClosed();

        std::vector<Ref<Screen>> m_Screens;
        std::vector<Ref<Screen>> m_NotShown;

        Vec2f m_SizeInUIPixels;
        float m_RealPixelsPerUIPixel = 1.0f;
    };
}
