#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/FileMistakes.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

#include "Look.h"

namespace Thane {
    struct LookTiming {
        std::optional<float> Seconds;
        std::optional<Thane::Ease> Ease;

        void TakeMissingFrom(const LookTiming& weaker);
    };

    class UIStyle : public Asset {
    public:
        static constexpr const char* TypeName = "UIStyle";
        const char* GetTypeName() const override { return TypeName; }

        void SetLook(const std::string& name, const Look& look);
        const std::map<std::string, Look>& GetLooks() const { return m_Looks; }

        uint64_t GetRevision() const { return m_Revision; }

        static std::vector<std::string> ListNames(const std::string& name);
        static LookPart CombineLooks(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names, const std::vector<LookPart Look::*>& states = {});

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        static LookTiming FindTiming(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names);
        static const Ref<UIStyle>& GetEngineStyle();
        static LookPart CombineWithEngineStyle(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names, const std::vector<LookPart Look::*>& states);

    private:
        static uint64_t MakeRevision();
        std::string FindSaveProblem() const override;
        void LoadLook(const YAML::Node& savedName, const YAML::Node& saved, const std::string& file);

        FileMistakes m_Mistakes { *this };
        std::map<std::string, Look> m_Looks;
        uint64_t m_Revision = MakeRevision();
    };
}
