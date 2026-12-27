#include <try_it/talk_box.h>

#include <try_it/controls.h>
#include <try_it/try_it.h>
#include <try_it/try_state.h>

using namespace Thane;

namespace Demo {
    static constexpr float BoxWidth = 1000.0f;
    static constexpr float BoxHeight = 330.0f;
    static constexpr float LettersPerSecond = 40.0f;

    static const Vec4f SpeakerColor = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f ReasonColor = { 1.0f, 0.55f, 0.5f, 1.0f };

    // The functions of its widgets keep it, so it goes with them
    Ref<TalkBox> TalkBox::Add(Widget& parent) {
        const Ref<TalkBox> box = CreateRef<TalkBox>();

        Panel& room = parent.Add<Panel>();
        room.Width = BoxWidth;
        room.Height = BoxHeight;

        Column& column = room.Add<Column>();
        column.IsShown = [box] { return box->m_Talk.IsRunning(); };
        column.Width = column.Height = Size::Fill();
        column.Padding = Vec2f(28.0f, 20.0f);
        column.Gap = 10.0f;
        column.Back.Color = BoxColor;

        box->m_Speaker = &AddWords(column, "", WordSize, SpeakerColor);
        box->m_Line = &AddWords(column, "", 32.0f, WordColor);
        box->m_Line->Width = Size::Fill();
        box->m_Line->Typewriter = { .LettersPerSecond = LettersPerSecond };

        box->m_Answers = &column.Add<Column>();
        box->m_Answers->IsShown = [box] { return !box->m_Line->IsTyping() && !box->m_Talk.GetAnswers().empty(); };
        box->m_Answers->Width = Size::Fill();
        box->m_Answers->Gap = 6.0f;

        Button& goOn = column.Add<Button>("Go on");
        goOn.IsShown = [box] { return box->m_Line->IsTyping() || box->m_Talk.GetAnswers().empty(); };
        goOn.StartsFocused = true;
        goOn.OnClick = [box] { box->GoOn(); };

        return box;
    }

    // Answers that come later than their line come with that line again, and it was read already
    void TalkBox::OnEvent(const DialogueSaid& said) {
        const bool wasRead = said.Talk == m_Talk && !said.Answers.empty() && said.Line.Words == m_Line->Text.Get();
        m_Talk = said.Talk;
        TryIt::Saw((said.Line.Speaker.empty() ? "Nobody" : said.Line.Speaker) + ": " + said.Line.Words.Get() + (said.Answers.empty() ? "" : ", with " + std::to_string(said.Answers.size()) + " answers"));

        m_Speaker->Text = Text(said.Line.Speaker);
        m_Line->Text = said.Line.Words;
        if (!wasRead)
            m_Line->TypeAgain();

        ShowAnswers(said.Answers);
    }

    void TalkBox::OnEvent(const DialogueEnded& ended) {
        if (ended.Talk == m_Talk)
            TryIt::Saw(ended.WasStopped ? "The talk was stopped" : "The talk came to its end");
    }

    void TalkBox::GoOn() {
        if (m_Line->IsTyping())
            m_Line->ShowAll();
        else if (!m_Talk.NextLine())
            TryIt::Saw("Go on does nothing now");
    }

    void TalkBox::ShowAnswers(const std::vector<TalkAnswer>& answers) {
        m_Answers->Clear();
        for (size_t i = 0; i < answers.size(); i++) {
            Button& button = m_Answers->Add<Button>(answers[i].Words);
            button.Width = Size::Fill();
            button.Spread = Spread::Between;
            button.IsEnabled = answers[i].CanBePicked;
            button.CanFocusWhenOff = true;
            button.OnClick = [talk = m_Talk, i, words = answers[i].Words] {
                TryIt::Saw("Picked: " + words.Get());
                talk.Pick((int)i);
            };

            if (!answers[i].CanBePicked)
                AddWords(button, answers[i].Reason, 24.0f, ReasonColor);
        }
    }
}
