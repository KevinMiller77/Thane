#pragma once

#include <vector>

#include <Asset/FileMistakes.h>
#include <Dialogue/DialogueStep.h>

namespace Thane {
    class DialogueChecker {
    public:
        void LeaveOutMistakes(std::vector<DialogueStep>& steps);

        const std::vector<FileMistake>& GetMistakes() const { return m_Mistakes; }

    private:
        std::vector<FileMistake> m_Mistakes;
    };
}
