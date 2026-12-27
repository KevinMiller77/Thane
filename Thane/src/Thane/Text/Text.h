#pragma once

#include <concepts>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class Text;
    struct FoundWords;

    class TextValue {
    public:
        template<typename Number>
            requires (std::is_arithmetic_v<Number> && !std::same_as<Number, bool> && !std::same_as<Number, char>)
        TextValue(Number number) {
            if constexpr (std::signed_integral<Number>)
                m_Value = (int64_t)number;
            else if constexpr (std::unsigned_integral<Number>)
                m_Value = KeepNumber((uint64_t)number);
            else if constexpr (std::same_as<Number, float>)
                m_Value = KeepNumber(number);
            else
                m_Value = KeepNumber((double)number);
        }

        TextValue(const char* word) : m_Value(std::string(word)) {}
        TextValue(const std::string& word) : m_Value(word) {}
        TextValue(const Text& text);

        bool operator==(const TextValue& other) const;

    private:
        using Value = std::variant<int64_t, double, std::string, Ref<Text>>;

        static Value KeepNumber(uint64_t number);
        static Value KeepNumber(float number);
        static Value KeepNumber(double number);

        std::string Get(int digits) const;
        std::string GetRichText(int digits) const;
        std::optional<std::string> WriteIfNumber(int digits) const;
        bool HasOnlyOtherNumbers(const TextValue& other) const;

        YAML::Node Save() const;
        static TextValue Load(const YAML::Node& saved);

        Value m_Value;

        friend class Text;
    };

    using TextValues = std::map<std::string, TextValue>;

    struct NameInText {
        std::string Name;
        std::string NameWithDigits;

        std::vector<std::string> ValuesBeside;
    };

    class Text {
    public:
        Text() = default;
        Text(const char* words, const TextValues& values = {}) : m_Words(words), m_Values(values) {}
        Text(const std::string& words, const TextValues& values = {}) : m_Words(words), m_Values(values) {}

        std::string Get() const { return FillIn(false); }
        std::string GetRichText() const { return FillIn(true); }
        const std::string& GetID() const { return m_ID; }
        std::vector<NameInText> FindNamesWithoutValue() const;

        bool operator==(const Text& other) const = default;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    THANE_INTERNAL:
        const std::string& GetIDOrWords() const { return m_ID.empty() ? m_Words : m_ID; }
        bool HasOnlyOtherNumbers(const Text& other) const;

        using FindValue = std::function<std::optional<TextValue>(const std::string& name)>;
        Text WithValues(const FindValue& findValue, const std::vector<std::string>& knownNames) const;

    private:
        std::string FillIn(bool isRichText) const;
        const std::string& ChooseForm(const FoundWords& found) const;
        void ReportNoNumber(const std::string& count) const;
        void ReportUnknownName(const std::string& name, const std::string& words, const std::vector<std::string>& knownNames = {}) const;

        static Text LoadMap(const YAML::Node& data);
        static TextValues LoadValues(const YAML::Node& saved);

        std::string m_ID;
        std::string m_Words;
        TextValues m_Values;

        friend Text TextID(const std::string& id, const TextValues& values);
    };

    Text TextID(const std::string& id, const TextValues& values = {});
}
