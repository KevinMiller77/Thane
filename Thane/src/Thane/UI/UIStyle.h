#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

#include "Look.h"

namespace Thane {
    class UIStyle : public Asset {
    public:
        static constexpr const char* TypeName = "UIStyle";
        const char* GetTypeName() const override { return TypeName; }

        void SetLook(const std::string& name, const Look& look);
        const std::map<std::string, Look>& GetLooks() const { return m_Looks; }

        uint64_t GetRevision() const { return m_Revision; }

        static LookPart CombineLooks(const std::vector<Ref<UIStyle>>& styles, const std::string& name, const std::string& typeName, LookPart Look::* state = nullptr);

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    THANE_INTERNAL:
        static const Ref<UIStyle>& GetEngineStyle();

    private:
        static uint64_t MakeRevision();
        void LoadLook(const YAML::Node& savedName, const YAML::Node& saved, const std::string& file);

        std::map<std::string, Look> m_Looks;
        uint64_t m_Revision = MakeRevision();
    };
}
