#include <pause_menu.h>

#include <algorithm>
#include <array>
#include <cmath>

#include <show_parts.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( PauseMenuActionSet );

    struct Slider {
        std::string Title;
        Volume Kind;
    };

    static const std::array<Slider, 3> Sliders = { { { "Master", Volume::Master }, { "Music", Volume::Music }, { "SFX", Volume::Effects } } };

    static constexpr char Title[] = "PAUSED";
    static constexpr char Help[] = "{MoveInMenu} change     {OpenParts} parts of the show     {OpenTryIt} try it     {CloseMenu} go on";

    static constexpr float VolumeStep = 0.05f;

    static constexpr float PanelWidth = 640.0f;
    static constexpr float PanelHeight = 380.0f;
    static constexpr float RowHeight = 64.0f;
    static constexpr float FirstRow = 60.0f;
    static constexpr float TitleRow = 130.0f;
    static constexpr float HelpRow = -160.0f;

    static constexpr float TitleLeft = -270.0f;
    static constexpr float BarLeft = -130.0f;
    static constexpr float BarWidth = 300.0f;
    static constexpr float BarHeight = 10.0f;
    static constexpr float KnobSize = 24.0f;
    static constexpr float PercentLeft = 200.0f;

    static constexpr float TitleSize = 40.0f;
    static constexpr float RowSize = 26.0f;
    static constexpr float HelpSize = 18.0f;

    static const Vec4f Shade = { 0.0f, 0.0f, 0.0f, 0.55f };
    static const Vec4f PanelColor = { 0.03f, 0.04f, 0.07f, 0.95f };
    static const Vec4f BarColor = { 0.2f, 0.27f, 0.3f, 1.0f };
    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f Gray = { 0.65f, 0.65f, 0.65f, 1.0f };
    static const Vec4f Brass = { 0.85f, 0.55f, 0.27f, 1.0f };
    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };

    static float GetRowPlace(size_t row) {
        return FirstRow - RowHeight * row;
    }

    static void DrawBox(const Vec2f& middle, const Vec2f& size, const Vec4f& color) {
        Renderer2D::DrawQuad(middle, { size.X, size.Y, 1.0f }, Vec3f(), color);
    }

    static void DrawWords(const std::string& words, const Vec2f& place, float size, const Vec4f& color, TextAlign align = TextAlign::Left) {
        const Ref<Font> font = Font::GetDefault();

        TextParams text;
        text.Align = align;
        text.Size = size;
        text.Color = color;
        text.RichText = true;

        const float middleOfLine = (font->GetAscent() - 0.5f) * size;
        Renderer2D::DrawString(words, font, Vec3f(place.X, place.Y - middleOfLine, 0.0f), text);
    }

    PauseMenu::PauseMenu() {
        PausesBelow = true;
        ActionSets = { AssetManager::Load<ActionSet>(Str::PauseMenuActionSet) };
    }

    void PauseMenu::OnDetach() {
        SaveVolumes();
    }

    void PauseMenu::OnUpdate(float ts) {
        if (Actions::WasTriggered(Str::Grab))
            GrabSlider();
        else if (!Actions::IsHeld(Str::Grab) && m_IsGrabbing) {
            m_IsGrabbing = false;
            PlaySound(Str::ShowClick);
        }

        if (!m_IsGrabbing)
            return;

        const float middle = Application::Get()->GetWindow()->GetWidth() * 0.5f;
        SetVolume(Sliders[m_Chosen].Kind, (Input::GetMousePos().X - middle - BarLeft) / BarWidth);
    }

    // The mouse counts from the top of the window, a drawing from the bottom
    void PauseMenu::GrabSlider() {
        const Ref<Window> window = Application::Get()->GetWindow();
        const Vec2f mouse = { Input::GetMousePos().X - window->GetWidth() * 0.5f, window->GetHeight() * 0.5f - Input::GetMousePos().Y };
        if (mouse.X < BarLeft - KnobSize || mouse.X > BarLeft + BarWidth + KnobSize)
            return;

        for (size_t row = 0; row < Sliders.size(); row++) {
            if (std::abs(mouse.Y - GetRowPlace(row)) > RowHeight * 0.5f)
                continue;

            m_Chosen = row;
            m_IsGrabbing = true;
        }
    }

    void PauseMenu::ChangeVolume(float change) {
        const Volume kind = Sliders[m_Chosen].Kind;
        SetVolume(kind, GetVolume(kind) + change);
    }

    void PauseMenu::OnEvent(const Triggered<Str::CloseMenu>& action) {
        PlaySound(Str::ShowClick);
        Close();
    }

    void PauseMenu::OnEvent(const Triggered<Str::MoveInMenu>& action) {
        const Vec2f way = action.Axis2D;
        if (std::abs(way.X) > std::abs(way.Y))
            ChangeVolume(way.X > 0.0f ? VolumeStep : -VolumeStep);
        else
            m_Chosen = (m_Chosen + (way.Y > 0.0f ? Sliders.size() - 1 : 1)) % Sliders.size();

        PlaySound(Str::ShowClick);
    }

    void PauseMenu::OnEvent(const Triggered<Str::OpenTryIt>& action) {
        TryIt::Open();
    }

    void PauseMenu::OnEvent(const Triggered<Str::OpenParts>& action) {
        AppStates::Push(CreateRef<PartsMenu>());
    }

    void PauseMenu::OnDraw(const Vec2f& screenSize) {
        const Vec2f middle = { screenSize.X * 0.5f, screenSize.Y * 0.5f };
        DrawBox(middle, screenSize, Shade);
        DrawBox(middle, { PanelWidth, PanelHeight }, PanelColor);
        DrawWords(Title, middle + Vec2f(0.0f, TitleRow), TitleSize, Yellow, TextAlign::Center);

        for (size_t row = 0; row < Sliders.size(); row++) {
            const float volume = GetVolume(Sliders[row].Kind), filled = BarWidth * volume;
            const Vec2f left = middle + Vec2f(0.0f, GetRowPlace(row));
            const bool isChosen = row == m_Chosen;

            DrawWords(Sliders[row].Title, left + Vec2f(TitleLeft, 0.0f), RowSize, isChosen ? Yellow : White);
            DrawBox(left + Vec2f(BarLeft + BarWidth * 0.5f, 0.0f), { BarWidth, BarHeight }, BarColor);
            DrawBox(left + Vec2f(BarLeft + filled * 0.5f, 0.0f), { filled, BarHeight }, Brass);
            DrawBox(left + Vec2f(BarLeft + filled, 0.0f), { KnobSize, KnobSize }, isChosen ? Yellow : Brass);
            DrawWords(std::to_string((int)std::lround(volume * 100.0f)) + "%", left + Vec2f(PercentLeft, 0.0f), RowSize, isChosen ? Yellow : White);
        }

        DrawWords(Help, middle + Vec2f(0.0f, HelpRow), HelpSize, Gray, TextAlign::Center);
    }
}
