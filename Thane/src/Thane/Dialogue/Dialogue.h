#pragma once

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/FileMistakes.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/DialogueSteps.h>
#include <Tables/DataTable.h>

namespace Thane {
    class Dialogue : public Asset {
    public:
        static constexpr const char* TypeName = "Dialogue";
        const char* GetTypeName() const override { return TypeName; }

        DialogueSteps& AddPart(const std::string& name);
        void SetNotes(const std::map<std::string, std::string>& notes);
        void SetSpeakers(const Ref<DataTable>& table);
        void SetRemembersLines(bool remembersLines);

        bool AnalyzeForMistakes() const { return !m_Mistakes.DescribeSaveProblem().empty(); }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        struct Part {
            std::string Name;
            DialogueSteps Steps;
        };

        const std::deque<Part>& GetParts() const { return m_Parts; }
        std::deque<Part> CopyPartsForTalk() const;
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }
        const AssetRef<DataTable>& GetSpeakers() const { return m_Speakers; }
        bool RemembersLines() const { return m_RemembersLines; }

    private:
        std::string FindSaveProblem() const override;
        bool HasSameOrder(const YAML::Node& data, const YAML::Node& other) const override;

        void WarnIfSaveForgetsIt(const std::deque<Part>& parts) const;

        void LoadNotes(const YAML::Node& data);
        void LoadSpeakers(const YAML::Node& data);
        void LoadParts(const YAML::Node& parts);
        std::optional<std::vector<std::string>> FindSpeakerNames() const;

        std::deque<Part> m_Parts;
        std::map<std::string, std::string> m_Notes;
        AssetRef<DataTable> m_Speakers;
        bool m_RemembersLines = false;
        bool m_HasPartsFromCode = false;

        FileMistakes m_Mistakes { *this };
    };
}
