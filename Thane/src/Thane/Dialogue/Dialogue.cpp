#include "Dialogue.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetManager.h>
#include <Asset/AssetRefYAML.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

#include "DialogueChecker.h"
#include "DialogueReader.h"
#include "DialogueWords.h"
#include "DialogueWriter.h"
#include "StepMarks.h"

namespace Thane {
    LogStr( NoData,         "the Data of a dialogue must be a map with Parts in it" );
    LogStr( NoParts,        "Parts must be a map from names to their steps" );
    LogStr( NoStart,        "there is no part Start, and a dialogue begins with it" );
    LogStr( NoPartName,     "a part needs a name" );
    LogStr( WrongSpeakers,  "Speakers needs the ID of a data table" );
    LogStr( WrongRemembers, "RemembersLines is true or false" );
    LogStr( MadeInCode,     ", made in code: " );

    // Goes on with the part if it is there already. What it gave before stays valid
    DialogueSteps& Dialogue::AddPart(const std::string& name) {
        MarkDirty();
        m_HasPartsFromCode = true;

        const auto known = std::find_if(m_Parts.begin(), m_Parts.end(), [&](const Part& part) { return part.Name == name; });
        return known != m_Parts.end() ? known->Steps : m_Parts.emplace_back(Part { name, {} }).Steps;
    }

    static bool IsRememberedInSave(const StepOrAnswer& checked) {
        return checked.Once == Once::Playthrough || checked.Once == Once::Profile;
    }

    // What it is known by. Nothing if no step has to be known again
    static std::optional<std::string> FindFirstRememberedInSave(const std::vector<DialogueStep>& steps) {
        for (const DialogueStep& step : steps) {
            if (step.Pick != PickOrder::Random || IsRememberedInSave(step))
                return DescribeStep(step);

            const auto answer = std::find_if(step.Answers.begin(), step.Answers.end(), [](const DialogueAnswer& checked) { return IsRememberedInSave(checked); });
            if (answer != step.Answers.end())
                return GetMark(*answer);

            for (const std::vector<DialogueStep>* list : GetListsInside(step)) {
                if (const std::optional<std::string> found = FindFirstRememberedInSave(*list))
                    return found;
            }
        }

        return std::nullopt;
    }

    // Without a name it is known by its ID, and that is another one in the next run. Told once for what it remembers, because a game can make it anew for each talk
    void Dialogue::WarnIfSaveForgetsIt(const std::deque<Part>& parts) const {
        if (!GetCodeName().empty() || AssetManager::HasFile(*this))
            return;

        std::optional<std::string> remembered;
        for (const Part& part : parts) {
            const std::vector<DialogueStep>& steps = part.Steps.GetAll();
            if (!remembered)
                remembered = m_RemembersLines && !steps.empty() ? DescribeStep(steps.front()) : FindFirstRememberedInSave(steps);
        }

        static std::set<std::string> s_Reported;
        if (remembered && s_Reported.insert(*remembered).second)
            LOG_WRN("[Dialogue] A dialogue made in code has no name, so a save can't tell later what was already said in it. Give it one with SetCodeName\n");
    }

    // The load has checked what stands in the file, but nothing has checked what is made in code. Each mistake is told once
    std::deque<Dialogue::Part> Dialogue::CopyPartsForTalk() const {
        std::deque<Part> parts = m_Parts;
        if (!m_HasPartsFromCode)
            return parts;

        std::vector<std::string> names;
        for (const Part& part : parts)
            names.push_back(part.Name);

        DialogueChecker checker(names);
        if (const std::optional<std::vector<std::string>> speakers = FindSpeakerNames())
            checker.AllowOnlySpeakers(*speakers);

        for (Part& part : parts) {
            std::vector<DialogueStep> steps = part.Steps.GetAll();
            checker.LeaveOutMistakes(part.Name, steps);
            part.Steps = DialogueSteps(steps);
        }

        static std::set<std::string> s_Reported;
        for (const std::vector<FileMistake>* mistakes : { &checker.GetMistakes(), &checker.GetWrongNames(), &checker.GetWrongNamesOfProject() }) {
            for (const FileMistake& mistake : *mistakes) {
                const std::string problem = GetCodeNameOrID() + LogStr::MadeInCode + mistake.Problem;
                if (mistake.Line == 0 && s_Reported.insert(problem).second)
                    LOG_ERR("[Dialogue] %s\n", problem.c_str());
            }
        }

        WarnIfSaveForgetsIt(parts);

        return parts;
    }

    void Dialogue::SetNotes(const std::map<std::string, std::string>& notes) {
        m_Notes = notes;
        MarkDirty();
    }

    // By has to be a row of it, as with Speakers in a file
    void Dialogue::SetSpeakers(const Ref<DataTable>& table) {
        m_Speakers = table;
        MarkDirty();
    }

    void Dialogue::SetRemembersLines(bool remembersLines) {
        m_RemembersLines = remembersLines;
        MarkDirty();
    }

    // What is made in code can have mistakes too, and the next load would leave those steps out
    std::string Dialogue::FindSaveProblem() const {
        const std::string problem = m_Mistakes.DescribeSaveProblem();
        if (!problem.empty())
            return problem;

        DialogueChecker checker;
        for (const Part& part : m_Parts) {
            if (part.Name.empty())
                return LogStr::NoPartName;

            std::vector<DialogueStep> steps = part.Steps.GetAll();
            checker.LeaveOutMistakes(part.Name, steps);
        }

        return checker.GetMistakes().empty() ? "" : checker.GetMistakes()[0].Problem;
    }

    // Each variable is heard at once, so the order of Set and Add counts, and of the parts as a person reads them.
    // A part or a variable can have such a name too, and then there is a list behind it
    bool Dialogue::HasSameOrder(const YAML::Node& data, const YAML::Node& other) const {
        const auto isSame = [](const auto& entry, const auto& otherEntry) { return entry.first.Scalar() == otherEntry.first.Scalar(); };

        if (data.IsSequence())
            return std::equal(data.begin(), data.end(), other.begin(), other.end(), [this](const auto& item, const auto& otherItem) { return HasSameOrder(item, otherItem); });
        if (!data.IsMap())
            return true;

        return std::all_of(data.begin(), data.end(), [&](const auto& entry) {
            const std::string word = entry.first.Scalar();
            const YAML::Node otherValue = other[word];
            const bool hasOrder = entry.second.IsMap() && (word == Str::Set || word == Str::Add || word == Str::Parts);
            const bool isInOrder = !hasOrder || std::equal(entry.second.begin(), entry.second.end(), otherValue.begin(), otherValue.end(), isSame);
            return isInOrder && HasSameOrder(entry.second, otherValue);
        });
    }

    void Dialogue::Serialize(YAML::Node& data) const {
        if (m_Speakers.GetID().IsValid())
            data[Str::Speakers] = m_Speakers;
        if (m_RemembersLines)
            data[Str::RemembersLines] = true;
        if (!m_Notes.empty())
            data[Str::Notes] = m_Notes;

        YAML::Node parts(YAML::NodeType::Map);
        for (const Part& part : m_Parts)
            parts.force_insert(part.Name, WriteSteps(part.Steps.GetAll()));

        data[Str::Parts] = parts;
    }

    void Dialogue::LoadNotes(const YAML::Node& data) {
        const YAML::Node notes = FindFirstWithValue(data, Str::Notes);
        try {
            if (!IsMissing(notes))
                m_Notes = ReadNotes(notes);
        } catch (const YAML::Exception& error) {
            m_Mistakes.Log({ error.mark.line + 1, error.msg });
        }
    }

    // Without one, as in a tool, nobody knows the variables, the speakers and the other dialogues
    static bool IsProjectOpen() {
        return !AssetManager::GetAssetFolder().empty();
    }

    void Dialogue::LoadSpeakers(const YAML::Node& data) {
        const YAML::Node speakers = FindFirstWithValue(data, Str::Speakers);
        const GUID id = GUID::FromString(ReadText(speakers));
        if (id.IsValid())
            m_Speakers = IsProjectOpen() ? speakers.as<AssetRef<DataTable>>() : AssetRef<DataTable>::WithoutLoading(id);
        else if (!IsMissing(speakers))
            m_Mistakes.Log(speakers, LogStr::WrongSpeakers);

        for (const auto& entry : data) {
            const bool isEmpty = ReadText(entry.first) == Str::Speakers && IsMissing(speakers);
            if (isEmpty)
                m_Mistakes.Log(entry.first, LogStr::WrongSpeakers);
        }
    }

    // Nothing if any name may speak. Also if the table has mistakes, because a row that was left out would be a false error here
    std::optional<std::vector<std::string>> Dialogue::FindSpeakerNames() const {
        const Ref<DataTable> table = m_Speakers.Get();
        if (!table || table->CouldNotBeLoaded() || table->AnalyzeForMistakes())
            return std::nullopt;

        std::vector<std::string> names;
        for (const SavedRow& row : table->GetRows())
            names.push_back(row.ID);
        for (const auto& [oldID, newID] : table->GetNewIDsByOldID())
            names.push_back(oldID);

        return names;
    }

    // One that isn't a list doesn't hide another one with the same name below it
    void Dialogue::LoadParts(const YAML::Node& parts) {
        std::vector<std::string> names;
        for (const auto& entry : parts)
            names.push_back(ReadText(entry.first));

        DialogueChecker checker(names);
        if (const std::optional<std::vector<std::string>> speakers = FindSpeakerNames())
            checker.AllowOnlySpeakers(*speakers);

        std::map<std::string, int> linesByName;
        for (const auto& entry : parts) {
            const std::string name = ReadText(entry.first);
            const auto first = linesByName.find(name);

            if (name.empty()) {
                m_Mistakes.LogNoID(entry.first);
            } else if (first != linesByName.end()) {
                m_Mistakes.LogTwice(entry.first, name, first->second);
            } else if (!entry.second.IsSequence()) {
                m_Mistakes.Log(entry.first, name + LogStr::NoSteps);
            } else {
                linesByName[name] = GetLineInFile(entry.first);

                std::vector<DialogueStep> steps = ReadSteps(entry.second);
                checker.LeaveOutMistakes(name, steps);
                m_Parts.push_back({ name, DialogueSteps(steps) });
            }
        }

        for (const FileMistake& mistake : checker.GetMistakes())
            m_Mistakes.Log(mistake);
        for (const FileMistake& mistake : checker.GetWrongNames())
            m_Mistakes.LogButKeep(mistake);
        for (const FileMistake& mistake : IsProjectOpen() ? checker.GetWrongNamesOfProject() : std::vector<FileMistake>())
            m_Mistakes.LogButKeep(mistake);
    }

    bool Dialogue::Deserialize(const YAML::Node& data, uint32_t version) {
        if (!IsMissing(data) && !data.IsMap())
            throw YAML::RepresentationException(data.Mark(), LogStr::NoData);

        const YAML::Node parts = FindFirstWithValue(data, Str::Parts);
        if (!IsMissing(parts) && !parts.IsMap())
            throw YAML::RepresentationException(parts.Mark(), LogStr::NoParts);

        const bool isMisspelled = m_Mistakes.LogWrongKeys(data, { Str::Speakers, Str::RemembersLines, Str::Notes, Str::Parts }) && IsMissing(parts);
        const bool hasStart = std::any_of(parts.begin(), parts.end(), [](const auto& entry) { return ReadText(entry.first) == Str::Start; });
        if (!hasStart && !isMisspelled)
            m_Mistakes.LogButKeep({ GetLineInFile(IsMissing(parts) ? data : parts), LogStr::NoStart });

        const YAML::Node remembers = FindFirstWithValue(data, Str::RemembersLines);
        const bool isTrueOrFalse = remembers.IsScalar() && YAML::convert<bool>::decode(remembers, m_RemembersLines);
        if (!IsMissing(remembers) && !isTrueOrFalse)
            m_Mistakes.Log(remembers, LogStr::WrongRemembers);

        LoadNotes(data);
        LoadSpeakers(data);
        LoadParts(parts);

        return true;
    }
}
