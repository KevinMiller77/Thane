#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <Asset/FileMistakes.h>
#include <Dialogue/DialogueStep.h>
#include <Utils/GUID.h>

namespace Thane {
    class DialogueChecker {
    public:
        DialogueChecker() = default;
        explicit DialogueChecker(const std::vector<std::string>& partNames) : m_PartNames(partNames) {}

        void AllowOnlySpeakers(const std::vector<std::string>& names) { m_Speakers = names; }

        void LeaveOutMistakes(const std::string& part, std::vector<DialogueStep>& steps);

        const std::vector<FileMistake>& GetMistakes() const { return m_Mistakes; }
        const std::vector<FileMistake>& GetWrongNames() const { return m_WrongNames; }
        const std::vector<FileMistake>& GetWrongNamesOfProject() const { return m_WrongNamesOfProject; }

    private:
        struct OtherDialogue {
            std::string Path;
            std::vector<std::string> PartNames;
        };

        void Report(std::vector<FileMistake>& mistakes, const FileMistake& mistake) const;

        template<typename T>
        void KeepRightOnes(std::vector<T>& list, const char* name, const char* leftOut);
        void LeaveOutInside(const std::string& place, std::vector<DialogueStep>& steps);
        bool CheckInside(DialogueStep& step);
        bool CheckInside(DialogueAnswer& answer);

        void CheckNames(const StepOrAnswer& checked);
        void CheckMarkIsFree(const StepOrAnswer& checked, const std::string& mark);
        void CheckVariables(const StepOrAnswer& checked);
        void CheckEffects(const std::vector<VariableEffect>& effects, const Conditions::KnownNames& known, const char* cant);
        void CheckTarget(const DialogueTarget& target, int line);
        const OtherDialogue* FindOther(const GUID& id);

        std::vector<std::string> m_Place;

        std::optional<std::vector<std::string>> m_PartNames;
        std::optional<std::vector<std::string>> m_Speakers;
        std::map<GUID, OtherDialogue> m_OthersByID;
        std::set<std::string> m_NamesThatRemember;
        std::set<std::pair<Once, std::string>> m_UsedUpMarks;

        std::optional<std::optional<Conditions::KnownNames>> m_KnownVariables;

        std::vector<FileMistake> m_Mistakes;
        std::vector<FileMistake> m_WrongNames;
        std::vector<FileMistake> m_WrongNamesOfProject;
    };
}
