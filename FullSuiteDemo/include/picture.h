#pragma once

#include <string>

#include <Thane.h>

namespace Demo {
    // The current scene, drawn a second time where the game can ask who is seen at a place
    class Picture {
    public:
        void DrawScene();

        int CountSeen(const std::string& name, const Thane::Vec2f& from, const Thane::Vec2f& to) const;
        bool IsSeenAt(const std::string& name, const Thane::Vec2f& place) const { return CountSeen(name, place, place) == 1; }

    private:
        int GetPixel(const Thane::Vec2f& place) const;

        Ref<Thane::Framebuffer> m_Target;
        Thane::Vec2f m_Middle;
        Thane::Vec2f m_ViewSize;
    };

    // One color fills it, and a post effect changes that color
    class TintedPicture {
    public:
        TintedPicture(const Thane::Vec4f& color, const Ref<Thane::Material>& effect);

        void Draw(bool withEffect);

        static bool CanReadColor();
        Thane::Vec4f ReadColor() const;

    private:
        Ref<Thane::Framebuffer> m_Target;
        Ref<Thane::Scene> m_Scene;
        Ref<Thane::Material> m_Effect;
    };
}
