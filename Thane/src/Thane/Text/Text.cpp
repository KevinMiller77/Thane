#include "Text.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>
#include <vector>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include <Events/InputCodes.h>
#include <Prompts/InputPrompts.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( nan );
    Str( inf );

    static constexpr int s_AsManyAsNeeded = -1;
    static constexpr int s_MostDigits = 3;
    static constexpr char s_SignsOfZero[] = "-0.";

    static constexpr double s_AllAreWholeFrom = 9007199254740992.0;
    static constexpr double s_TooBigForWhole = 9223372036854775808.0;

    // Halves go away from zero. printf takes the even digit on one system and not on another
    static double RoundTo(double number, int digits) {
        double scale = 1.0;
        for (int i = 0; i < digits; i++)
            scale *= 10.0;

        const double scaled = number * scale;
        return std::abs(scaled) < s_AllAreWholeFrom ? std::round(scaled) / scale : number;
    }

    static std::string WriteNumber(double number, int digits) {
        if (std::isnan(number))
            return Str::nan;
        if (std::isinf(number))
            return (number < 0.0 ? "-" : "") + std::string(Str::inf);

        const int written = digits == s_AsManyAsNeeded ? s_MostDigits : digits;
        const double rounded = RoundTo(number, written);
        std::string text(std::snprintf(nullptr, 0, "%.*f", written, rounded) + 1, '\0');
        std::snprintf(text.data(), text.size(), "%.*f", written, rounded);
        text.pop_back();

        if (digits == s_AsManyAsNeeded && text.find('.') != std::string::npos) {
            text.erase(text.find_last_not_of('0') + 1);
            if (text.back() == '.')
                text.pop_back();
        }

        const bool isZero = text.find_first_not_of(s_SignsOfZero) == std::string::npos;
        return isZero && text[0] == '-' ? text.substr(1) : text;
    }

    static std::string WriteWholeNumber(int64_t number, int digits) {
        return std::to_string(number) + (digits > 0 ? "." + std::string(digits, '0') : "");
    }

    // Doubled signs are shown once by a rich text, and never start a tag or a picture
    static std::string DoubleSigns(const std::string& text) {
        std::string doubled;
        for (char c : text)
            doubled.append(c == '[' || c == '{' ? 2 : 1, c);

        return doubled;
    }

    // Without this, a single sign at the end would make a tag or a picture with what comes next
    static void DoubleLastSign(std::string& text) {
        if (text.empty() || (text.back() != '[' && text.back() != '{'))
            return;

        const size_t count = text.size() - (text.find_last_not_of(text.back()) + 1);
        if (count % 2 == 1)
            text += text.back();
    }

    static bool IsPrompt(const std::string& name) {
        return InputCode::FromName(name).IsKnown() || Actions::IsKnown(name);
    }

    static bool IsFirstTime(const std::string& problem) {
        static std::set<std::string> s_Reported;
        return s_Reported.insert(problem).second;
    }

    TextValue::TextValue(const Text& text) : m_Value(CreateRef<Text>(text)) {}

    TextValue::Value TextValue::KeepNumber(uint64_t number) {
        if (number > (uint64_t)std::numeric_limits<int64_t>::max())
            return (double)number;

        return (int64_t)number;
    }

    // As it was written: 40000.1f is 40000.1, and not the 40000.1015625 it is as a double
    TextValue::Value TextValue::KeepNumber(float number) {
        if (!std::isfinite(number))
            return (double)number;

        char shortest[64];
        *std::to_chars(shortest, shortest + sizeof(shortest) - 1, number).ptr = '\0';

        return KeepNumber(std::strtod(shortest, nullptr));
    }

    TextValue::Value TextValue::KeepNumber(double number) {
        const bool isWhole = std::abs(number) < s_TooBigForWhole && number == std::trunc(number);
        if (isWhole)
            return (int64_t)number;

        return number;
    }

    bool TextValue::operator==(const TextValue& other) const {
        const Ref<Text>* text = std::get_if<Ref<Text>>(&m_Value);
        const Ref<Text>* otherText = std::get_if<Ref<Text>>(&other.m_Value);
        if (text && otherText)
            return **text == **otherText;

        const double* number = std::get_if<double>(&m_Value);
        const double* otherNumber = std::get_if<double>(&other.m_Value);
        if (number && otherNumber && std::isnan(*number) && std::isnan(*otherNumber))
            return true;

        return m_Value == other.m_Value;
    }

    std::string TextValue::Get(int digits) const {
        if (const int64_t* number = std::get_if<int64_t>(&m_Value))
            return WriteWholeNumber(*number, digits);
        if (const double* number = std::get_if<double>(&m_Value))
            return WriteNumber(*number, digits);
        if (const std::string* word = std::get_if<std::string>(&m_Value))
            return *word;

        return std::get<Ref<Text>>(m_Value)->Get();
    }

    // The tags in another text are the game's own, so they count. Those in a word may be a player's
    std::string TextValue::GetRichText(int digits) const {
        const Ref<Text>* text = std::get_if<Ref<Text>>(&m_Value);
        return text ? (*text)->GetRichText() : DoubleSigns(Get(digits));
    }

    Text TextID(const std::string& id, const TextValues& values) {
        Text text("", values);
        text.m_ID = id;

        return text;
    }

    static int SplitOffDigits(std::string& name) {
        const size_t colon = name.size() < 2 ? std::string::npos : name.size() - 2;
        if (colon == std::string::npos || name[colon] != ':' || name.back() < '0' || name.back() > '9')
            return s_AsManyAsNeeded;

        const int digits = name.back() - '0';
        name.erase(colon);

        return digits;
    }

    // Words without values and without an ID stay exactly as they are
    std::string Text::FillIn(bool isRichText) const {
        if (m_ID.empty() && m_Values.empty())
            return m_Words;
        if (m_Words.empty())
            return isRichText ? DoubleSigns(m_ID) : m_ID;

        std::string filled;
        for (size_t i = 0; i < m_Words.size(); i++) {
            const bool isDoubled = m_Words.compare(i, 2, "{{") == 0 || (isRichText && m_Words.compare(i, 2, "[[") == 0);
            if (isDoubled) {
                filled.append(isRichText ? 2 : 1, m_Words[i++]);
                continue;
            }

            const size_t close = m_Words[i] == '{' ? m_Words.find('}', i) : std::string::npos;
            if (close == std::string::npos) {
                filled += m_Words[i];
                continue;
            }

            const std::string inside = m_Words.substr(i + 1, close - i - 1);
            std::string name = inside;
            const int digits = SplitOffDigits(name);

            if (const auto value = m_Values.find(name); value != m_Values.end()) {
                if (isRichText)
                    DoubleLastSign(filled);

                filled += isRichText ? value->second.GetRichText(digits) : value->second.Get(digits);
                i = close;

                if (isRichText && IsFirstTime(name) && IsPrompt(name))
                    LOG_WRN("[Text] {%s} in \"%s\" is a value and also an action or input. The value is shown\n", name.c_str(), m_Words.c_str());
            } else if (IsPrompt(name)) {
                filled += "{" + inside + "}";
                i = close;
            } else {
                filled.append(isRichText ? 2 : 1, '{');
                if (name.find('{') == std::string::npos)
                    ReportUnknownName(name);
            }
        }

        return filled;
    }

    void Text::ReportUnknownName(const std::string& name) const {
        if (!IsFirstTime(m_Words + name))
            return;

        std::vector<std::string> names = Actions::GetKnownNames();
        for (const auto& [known, value] : m_Values)
            names.push_back(known);

        LOG_ERR("[Text] {%s} in \"%s\" is no value, action or input. Did you mean {%s}?\n", name.c_str(), m_Words.c_str(), InputPrompts::FindSimilarName(name, names).c_str());
    }
}
