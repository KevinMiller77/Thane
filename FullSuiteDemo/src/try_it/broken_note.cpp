#include <try_it/broken_note.h>

#include <cctype>
#include <map>

#include <Utils/FileIO.h>
#include <try_it/try_it.h>
#include <try_it/try_state.h>

using namespace Thane;

namespace Demo {
    static constexpr float NoteWidth = 1100.0f;
    static constexpr float TextHeight = 240.0f;

    static const Vec4f NoteColor = { 0.13f, 0.17f, 0.26f, 1.0f };
    static const Vec4f TextBackColor = { 0.03f, 0.04f, 0.07f, 1.0f };
    static const Vec4f Red = { 1.0f, 0.4f, 0.4f, 1.0f };
    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f Gray = { 0.75f, 0.75f, 0.75f, 1.0f };

    static const std::map<char, char> WithShift = {
        { '1', '!' }, { '2', '@' }, { '3', '#' }, { '4', '$' }, { '5', '%' }, { '6', '^' }, { '7', '&' }, { '8', '*' }, { '9', '(' }, { '0', ')' },
        { '-', '_' }, { '=', '+' }, { '[', '{' }, { ']', '}' }, { '\\', '|' }, { ';', ':' }, { '\'', '"' }, { ',', '<' }, { '.', '>' }, { '/', '?' }, { '`', '~' }
    };

    BrokenNote::BrokenNote(const std::filesystem::path& file) : AppState("BrokenNote"), m_File(file) {
        PausesBelow = true;
        Blocks = ActionBlocks::Everything;
    }

    void BrokenNote::OnAttach() {
        Screen& screen = AddScreen("BrokenNote");
        screen.UsesAppTime = true;

        Column& note = screen.Add<Column>();
        note.Place = Place::Center;
        note.Width = NoteWidth;
        note.Padding = Vec2f(40.0f, 32.0f);
        note.Gap = 16.0f;
        note.Back.Color = NoteColor;

        AddWords(note, "What went wrong?", 40.0f, Red);

        Panel& paper = note.Add<Panel>();
        paper.Width = Size::Fill();
        paper.Height = TextHeight;
        paper.Padding = Vec2f(20.0f, 16.0f);
        paper.Back.Color = TextBackColor;
        Label& text = AddWords(paper, [this] { return Text(m_Text + "_"); }, 28.0f, White);
        text.RichText = false;
        text.Width = Size::Fill();

        AddWords(note, "Enter or any gamepad button: save          Delete: take a letter back", 24.0f, Gray);
        screen.OnBack = [this] { Close(); };
    }

    void BrokenNote::OnDetach() {
        if (m_Text.empty())
            return;

        SaveFile(m_File, m_Text + "\n");
        TryIt::Saw("Note: " + m_Text);
    }

    // The engine has no text field yet. The key as on an American keyboard
    void BrokenNote::TypeKey(KeyCode key) {
        const bool isPrintable = key >= KeyCode::Space && key <= KeyCode::GraveAccent;
        if (key == KeyCode::Backspace && !m_Text.empty())
            m_Text.pop_back();
        if (!isPrintable)
            return;

        const bool hasShift = Input::IsKeyHeld(KeyCode::LeftShift) || Input::IsKeyHeld(KeyCode::RightShift);
        const char letter = (char)std::tolower((int)key);
        const auto shifted = WithShift.find(letter);
        if (!hasShift)
            m_Text += letter;
        else
            m_Text += shifted != WithShift.end() ? shifted->second : (char)std::toupper(letter);
    }

    // Nobody else hears it, or 3 in the text would be another mark. What is let go goes on, because it may have been pressed before
    void BrokenNote::Type(Event& event) {
        if (event.GetEventType() == EventType::KeyPressed) {
            const KeyCode key = (KeyCode)static_cast<KeyPressedEvent&>(event).GetKeyCode();
            const bool isEnd = key == KeyCode::Enter || key == KeyCode::KPEnter || key == KeyCode::Escape;
            event.Handle();
            if (isEnd)
                Close();
            else
                TypeKey(key);
        } else if (event.GetEventType() == EventType::GamepadInput) {
            const auto& input = static_cast<const GamepadInputEvent&>(event);
            const bool isStick = input.GetInput() == GamepadCode::LeftStick || input.GetInput() == GamepadCode::RightStick;
            if (input.GetValue() == Vec2f() || isStick)
                return;

            event.Handle();
            Close();
        }
    }
}
