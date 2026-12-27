#pragma once

#include <map>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/FileMistakes.h>
#include <Text/PluralRules.h>

namespace Thane {
    struct Translation {
        std::string LanguageCode;
        std::string Words;

        std::map<PluralForm, std::string> WordsByForm;

        bool operator==(const Translation& other) const = default;
    };

    struct TranslatedText {
        std::string ID;
        std::string Note;
        std::string Count;

        std::vector<Translation> Translations;
    };

    class TextTable : public Asset {
    public:
        static constexpr const char* TypeName = "TextTable";
        const char* GetTypeName() const override { return TypeName; }

        const std::vector<TranslatedText>& GetTexts() const { return m_Texts; }
        void SetTexts(const std::vector<TranslatedText>& texts);
        bool AnalyzeForMistakes() const { return !m_Mistakes.DescribeSaveProblem().empty(); }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        std::string FindSaveProblem() const override;

        bool LoadText(TranslatedText& text, const YAML::Node& saved);
        bool LoadForms(Translation& translation, const std::string& name, const YAML::Node& where, const YAML::Node& saved);
        bool LoadEntry(TranslatedText& text, const std::string& key, const YAML::Node& where, const YAML::Node& words);

        std::vector<TranslatedText> m_Texts;
        FileMistakes m_Mistakes { *this };
    };
}
