#pragma once

#include <concepts>
#include <map>
#include <string>
#include <type_traits>
#include <variant>

#include <Core/Ref.h>

namespace Thane {
    class Text;

    class TextValue {
    public:
        template<typename Number>
            requires (std::is_arithmetic_v<Number> && !std::same_as<Number, bool> && !std::same_as<Number, char>)
        TextValue(Number number) : m_Value((double)number) {}

        TextValue(const char* word) : m_Value(std::string(word)) {}
        TextValue(const std::string& word) : m_Value(word) {}
        TextValue(const Text& text);

        bool operator==(const TextValue& other) const;

    private:
        std::string Get(int digits) const;
        std::string GetRichText(int digits) const;

        std::variant<double, std::string, Ref<Text>> m_Value;

        friend class Text;
    };

    using TextValues = std::map<std::string, TextValue>;

    class Text {
    public:
        Text() = default;
        Text(const char* words, const TextValues& values = {}) : m_Words(words), m_Values(values) {}
        Text(const std::string& words, const TextValues& values = {}) : m_Words(words), m_Values(values) {}

        std::string Get() const { return FillIn(false); }
        std::string GetRichText() const { return FillIn(true); }
        const std::string& GetID() const { return m_ID; }

        bool operator==(const Text& other) const = default;

    private:
        std::string FillIn(bool isRichText) const;
        void ReportUnknownName(const std::string& name) const;

        std::string m_ID;
        std::string m_Words;
        TextValues m_Values;

        friend Text TextID(const std::string& id, const TextValues& values);
    };

    Text TextID(const std::string& id, const TextValues& values = {});
}
