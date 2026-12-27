#pragma once

#include <map>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/FileMistakes.h>
#include <Core/ThaneInternal.h>
#include <Dialogue/DialogueStep.h>

namespace Thane {
    class Dialogue : public Asset {
    public:
        static constexpr const char* TypeName = "Dialogue";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        struct Part {
            std::string Name;
            std::vector<DialogueStep> Steps;
        };

        const std::vector<Part>& GetParts() const { return m_Parts; }
        const std::map<std::string, std::string>& GetNotes() const { return m_Notes; }

    private:
        std::string FindSaveProblem() const override;
        bool HasSameOrder(const YAML::Node& data, const YAML::Node& other) const override;

        void LoadNotes(const YAML::Node& data);
        void LoadParts(const YAML::Node& parts);

        std::vector<Part> m_Parts;
        std::map<std::string, std::string> m_Notes;

        FileMistakes m_Mistakes { *this };
    };
}
