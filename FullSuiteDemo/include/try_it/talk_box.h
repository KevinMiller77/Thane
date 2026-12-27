#pragma once

#include <vector>

#include <Thane.h>

namespace Demo {
    class TalkBox : public Thane::EventListener<Thane::DialogueSaid, Thane::DialogueEnded> {
    public:
        static Ref<TalkBox> Add(Thane::Widget& parent);

        const Thane::Talk& GetTalk() const { return m_Talk; }

    protected:
        void OnEvent(const Thane::DialogueSaid& said) override;
        void OnEvent(const Thane::DialogueEnded& ended) override;

    private:
        void GoOn();
        void ShowAnswers(const std::vector<Thane::TalkAnswer>& answers);

        Thane::Talk m_Talk;

        Thane::Label* m_Speaker = nullptr;
        Thane::Label* m_Line = nullptr;
        Thane::Column* m_Answers = nullptr;
    };
}
