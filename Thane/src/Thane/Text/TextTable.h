#pragma once

#include <string>
#include <vector>

#include <Asset/Asset.h>

namespace Thane {
    struct Translation {
        std::string LanguageCode;
        std::string Words;

        bool operator==(const Translation& other) const = default;
    };

    struct TranslatedText {
        std::string ID;
        std::string Note;

        std::vector<Translation> Translations;
    };

    class TextTable : public Asset {
    public:
        static constexpr const char* TypeName = "TextTable";
        const char* GetTypeName() const override { return TypeName; }

        const std::vector<TranslatedText>& GetTexts() const { return m_Texts; }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        std::string FindSaveProblem() const override;

        void LogProblem(const YAML::Node& where, const std::string& problem);
        TranslatedText LoadText(const std::string& id, const YAML::Node& saved);
        bool LoadEntry(TranslatedText& text, const std::string& key, const YAML::Node& where, const YAML::Node& words);

        std::vector<TranslatedText> m_Texts;
        std::string m_FirstProblem;
    };
}
