#include "DialogueSteps.h"

#include <algorithm>
#include <cstdint>
#include <optional>

#include <Dialogue/DialogueStep.h>

#include "DialogueWords.h"

namespace Thane {
    // Also if it is there already, so that DialogueChecker finds a second one that would replace the first
    template<typename T>
    static T& Use(T& step, const std::string& word) {
        step.UsedWords.push_back({ word });
        return step;
    }

    // For words that go on with what is there
    template<typename T>
    static T& UseAgain(T& step, const std::string& word) {
        const bool isNew = std::none_of(step.UsedWords.begin(), step.UsedWords.end(), [&](const UsedWord& used) { return used.Word == word; });
        return isNew ? Use(step, word) : step;
    }

    // Nothing if one of them isn't a number
    static std::optional<Variables::Value> AddUp(const Variables::Value& one, const Variables::Value& other) {
        const int* whole = std::get_if<int>(&one);
        const int* otherWhole = std::get_if<int>(&other);
        if (whole && otherWhole)
            return (int)((int64_t)*whole + *otherWhole);

        const float* number = std::get_if<float>(&one);
        const float* otherNumber = std::get_if<float>(&other);
        if ((!whole && !number) || (!otherWhole && !otherNumber))
            return std::nullopt;

        return (whole ? (float)*whole : *number) + (otherWhole ? (float)*otherWhole : *otherNumber);
    }

    template<typename T>
    T& StepWords<T>::If(const std::string& name, const Variables::Value& value) {
        return If(name, Compare::Equal, value);
    }

    template<typename T>
    T& StepWords<T>::If(const std::string& name, Compare op, const Variables::Value& value) {
        UseAgain(GetThis().GetLast(), Str::If).If.Add(name, op, value);
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Once(Thane::Once once) {
        Use(GetThis().GetLast(), Str::Once).Once = once;
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Name(const std::string& name) {
        Use(GetThis().GetLast(), Str::Name).Name = name;
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Notes(const std::map<std::string, std::string>& notes) {
        Use(GetThis().GetLast(), Str::Notes).Notes = notes;
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Set(const std::string& name, const Variables::Value& value) {
        UseAgain(GetThis().GetForEffect(), Str::Set).Set.push_back({ name, value });
        return GetThis();
    }

    // A file has each name once, so equal ones are added up
    template<typename T>
    T& StepWords<T>::Add(const std::string& name, const Variables::Value& value) {
        std::vector<VariableEffect>& added = UseAgain(GetThis().GetForEffect(), Str::Add).Add;
        const auto known = std::find_if(added.begin(), added.end(), [&](const VariableEffect& effect) { return effect.Name == name; });
        if (const std::optional<Variables::Value> sum = known != added.end() ? AddUp(known->Value, value) : std::nullopt)
            known->Value = *sum;
        else
            added.push_back({ name, value });

        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Send(const std::string& name, const Variables& values) {
        Use(GetThis().GetForEffect(), Str::Send).Send = DialogueMessage { name, values };
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::SendAndWait(const std::string& name, const Variables& values) {
        Use(GetThis().GetForEffect(), Str::Send).Send = DialogueMessage { name, values, true };
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::JumpTo(const std::string& part, const GUID& dialogue) {
        Use(GetThis().GetForEffect(), Str::JumpTo).JumpTo = DialogueTarget { dialogue, part };
        return GetThis();
    }

    template<typename T>
    T& StepWords<T>::Visit(const std::string& part, const GUID& dialogue) {
        Use(GetThis().GetForEffect(), Str::Visit).Visit = DialogueTarget { dialogue, part };
        return GetThis();
    }

    template class StepWords<DialogueSteps>;
    template class StepWords<Answer>;

    DialogueSteps::DialogueSteps() = default;
    DialogueSteps::DialogueSteps(const std::vector<DialogueStep>& steps) : m_Steps(steps) {}
    DialogueSteps::DialogueSteps(const DialogueSteps& other) = default;
    DialogueSteps& DialogueSteps::operator=(const DialogueSteps& other) = default;
    DialogueSteps::~DialogueSteps() = default;

    // For words such as If and Once, which belong to the step before them. Without one they make a step that does nothing, and that is a mistake
    DialogueStep& DialogueSteps::GetLast() {
        return m_Steps.empty() ? m_Steps.emplace_back() : m_Steps.back();
    }

    DialogueStep& DialogueSteps::GetForEffect() {
        return m_Steps.emplace_back();
    }

    DialogueSteps& DialogueSteps::Say(const Text& words) {
        Use(m_Steps.emplace_back(), Str::Say).Say = words;
        return *this;
    }

    DialogueSteps& DialogueSteps::Say(const std::string& speaker, const Text& words) {
        Say(words);
        Use(m_Steps.back(), Str::By).By = speaker;

        return *this;
    }

    DialogueSteps& DialogueSteps::Answers(const std::vector<Answer>& answers) {
        DialogueStep& step = Use(m_Steps.emplace_back(), Str::Answers);
        for (const Answer& answer : answers)
            step.Answers.push_back(*answer.m_Answer);

        return *this;
    }

    DialogueSteps& DialogueSteps::Seconds(float seconds) {
        Use(GetLast(), Str::Seconds).Seconds = seconds;
        return *this;
    }

    DialogueSteps& DialogueSteps::Then(const DialogueSteps& steps) {
        const std::vector<DialogueStep> inside = steps.GetAll();
        Use(m_Steps.emplace_back(), Str::Then).Then = inside;

        return *this;
    }

    DialogueSteps& DialogueSteps::Else(const DialogueSteps& steps) {
        const std::vector<DialogueStep> inside = steps.GetAll();
        Use(GetLast(), Str::Else).Else = inside;

        return *this;
    }

    DialogueSteps& DialogueSteps::OneOf(const std::vector<DialogueSteps>& lists, PickOrder order) {
        DialogueStep& step = Use(m_Steps.emplace_back(), Str::OneOf);
        step.Pick = order;
        for (const DialogueSteps& steps : lists)
            step.OneOf.push_back(steps.GetAll());

        return *this;
    }

    DialogueSteps& DialogueSteps::End() {
        Use(m_Steps.emplace_back(), Str::End).Ends = true;
        return *this;
    }

    Answer::Answer(const Text& words) : m_Answer(CreateScope<DialogueAnswer>()) {
        Use(*m_Answer, Str::Say).Say = words;
    }

    Answer::Answer(const Answer& other) : m_Answer(CreateScope<DialogueAnswer>(*other.m_Answer)) {}

    Answer& Answer::operator=(const Answer& other) {
        *m_Answer = *other.m_Answer;
        return *this;
    }

    Answer::~Answer() = default;

    Answer& Answer::Reason(const Text& words) {
        Use(*m_Answer, Str::Reason).Reason = words;
        return *this;
    }

    Answer& Answer::Then(const DialogueSteps& steps) {
        Use(*m_Answer, Str::Then).Then = steps.GetAll();
        return *this;
    }
}
