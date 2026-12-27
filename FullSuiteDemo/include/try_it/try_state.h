#pragma once

#include <functional>
#include <string>

#include <Thane.h>

namespace Demo {
    class TryState : public Thane::AppState {
    public:
        explicit TryState(const std::string& name);

        void OnAttach() override;
        void OnDraw(const Thane::Vec2f& screenSize) override;

        void LiftStrip(float height) { m_StripHeight = height; }

    protected:
        virtual void BuildScreens() = 0;
        bool IsOnTop() const;

    private:
        void AddStrip();

        float m_StripHeight = 0.0f;
    };

    Thane::Label& AddWords(Thane::Widget& parent, const Thane::Live<Thane::Text>& words, float size, const Thane::Vec4f& color);
    Thane::Button& AddButton(Thane::Widget& parent, const std::string& name, const std::function<void()>& onClick = nullptr);
}
