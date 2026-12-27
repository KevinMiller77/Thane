#include "Text.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include <Events/InputCodes.h>
#include <Math/MathYAML.h>
#include <Prompts/InputPrompts.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

#include "Languages.h"
#include "TextTable.h"
#include "TextTables.h"

namespace Thane {
    Str( nan    );
    Str( inf    );

    Str( ID     );
    Str( Text   );
    Str( Values );

    LogStr( WrongForm,   "a text is its words, or { ID: ... } or { Text: ... }, both with Values if it has some" );
    LogStr( WrongID,     "the ID of a text is a word" );
    LogStr( WrongWords,  "the words of a text are a word or a sentence" );
    LogStr( WrongValues, "the Values of a text are a map from names to values" );
    LogStr( WrongValue,  "a value of a text is a number, a word, or another text" );
    LogStr( OfID,        " of the ID " );
    LogStr( UnknownKey,  " isn't known in a text. Did you mean " );
    LogStr( NeedsCount,  "Count has to name the value that decides, because there isn't exactly one" );
    LogStr( NotANumber,  " isn't one" );
    LogStr( NoSuchValue, " isn't among the values of the text" );

    static constexpr char s_InEachNumber[] = "0123456789.";

    static constexpr int s_AsManyAsNeeded = -1;
    static constexpr int s_MostDigits = 3;
    static constexpr char s_SignsOfZero[] = "-0.";
    static constexpr int s_DigitsBetweenThousands = 3;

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

    // Not a number and without end are words, so they stay as they are
    static std::string UseSignsOfLanguage(const std::string& number) {
        const bool hasDigits = number.find_first_of(s_InEachNumber) != std::string::npos;
        if (!hasDigits)
            return number;

        const Language& language = Languages::GetCurrent();
        const size_t point = std::min(number.find('.'), number.size());
        std::string shown = number.substr(0, point);

        const int firstDigit = number[0] == '-' ? 1 : 0;
        for (int i = (int)point - s_DigitsBetweenThousands; i > firstDigit; i -= s_DigitsBetweenThousands)
            shown.insert(i, language.Thousands);

        return point < number.size() ? shown + language.DecimalPoint + number.substr(point + 1) : shown;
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

    static std::string DescribeWords(const std::string& id, const std::string& words) {
        const std::string quoted = "\"" + words + "\"";
        return id.empty() ? quoted : quoted + LogStr::OfID + id;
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

    bool TextValue::HasOnlyOtherNumbers(const TextValue& other) const {
        const Ref<Text>* text = std::get_if<Ref<Text>>(&m_Value);
        const Ref<Text>* otherText = std::get_if<Ref<Text>>(&other.m_Value);
        if (text && otherText)
            return (*text)->HasOnlyOtherNumbers(**otherText);

        const auto isNumber = [](const Value& value) { return std::holds_alternative<int64_t>(value) || std::holds_alternative<double>(value); };
        return *this == other || (isNumber(m_Value) && isNumber(other.m_Value));
    }

    // Such as a time that counts on, so whoever shows it can go on too. Also true if nothing is different
    bool Text::HasOnlyOtherNumbers(const Text& other) const {
        return m_ID == other.m_ID && m_Words == other.m_Words && std::equal(m_Values.begin(), m_Values.end(), other.m_Values.begin(), other.m_Values.end(), [](const auto& one, const auto& another) {
            return one.first == another.first && one.second.HasOnlyOtherNumbers(another.second);
        });
    }

    // With a point in every language
    std::optional<std::string> TextValue::WriteIfNumber(int digits) const {
        if (const int64_t* number = std::get_if<int64_t>(&m_Value))
            return WriteWholeNumber(*number, digits);
        if (const double* number = std::get_if<double>(&m_Value))
            return WriteNumber(*number, digits);

        return std::nullopt;
    }

    std::string TextValue::Get(int digits) const {
        if (const std::optional<std::string> number = WriteIfNumber(digits))
            return UseSignsOfLanguage(*number);
        if (const std::string* word = std::get_if<std::string>(&m_Value))
            return *word;

        return std::get<Ref<Text>>(m_Value)->Get();
    }

    // The tags in another text are the game's own, so they count. Those in a word may be a player's
    std::string TextValue::GetRichText(int digits) const {
        const Ref<Text>* text = std::get_if<Ref<Text>>(&m_Value);
        return text ? (*text)->GetRichText() : DoubleSigns(Get(digits));
    }

    // A word like 12 is marked as one, or it would come back as a number
    YAML::Node TextValue::Save() const {
        YAML::Node saved;
        if (const int64_t* number = std::get_if<int64_t>(&m_Value)) {
            saved = *number;
        } else if (const double* number = std::get_if<double>(&m_Value)) {
            saved = TinyToZero(*number);
        } else if (const std::string* word = std::get_if<std::string>(&m_Value)) {
            saved = *word;
            if (!std::holds_alternative<std::string>(Load(saved).m_Value))
                MarkAsText(saved);
        } else {
            std::get<Ref<Text>>(m_Value)->Save(saved);
            if (saved.IsScalar()) {
                const std::string words = saved.Scalar();
                saved = YAML::Node(YAML::NodeType::Map);
                saved[Str::Text] = words;
            }
        }

        return saved;
    }

    // Nan and Inf are names, though some systems read them as numbers. The numbers are .nan and .inf
    TextValue TextValue::Load(const YAML::Node& saved) {
        if (saved.IsMap()) {
            Text text;
            text.Load(saved);
            return text;
        }

        if (!saved.IsScalar())
            throw YAML::RepresentationException(saved.Mark(), LogStr::WrongValue);

        const std::string& word = saved.Scalar();
        if (IsMarkedAsText(saved) || word.find_first_of(s_InEachNumber) == std::string::npos)
            return word;

        int64_t whole = 0;
        const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), whole);
        if (error == std::errc() && end == word.data() + word.size())
            return whole;

        double number = 0.0;
        return YAML::convert<double>::decode(saved, number) ? TextValue(number) : TextValue(word);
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

    // addName gets what is in braces. If it answers no, only the brace is over, and what follows counts by itself
    template<typename AddLetter, typename AddName>
    static void ReadWords(const std::string& words, bool isRichText, const AddLetter& addLetter, const AddName& addName) {
        for (size_t i = 0; i < words.size(); i++) {
            const bool isDoubled = words.compare(i, 2, "{{") == 0 || (isRichText && words.compare(i, 2, "[[") == 0);
            const size_t close = !isDoubled && words[i] == '{' ? words.find('}', i) : std::string::npos;

            if (close == std::string::npos) {
                addLetter(words[i], isDoubled);
                i += isDoubled ? 1 : 0;
            } else if (addName(words.substr(i + 1, close - i - 1))) {
                i = close;
            }
        }
    }

    static int FindShownDigits(const std::string& words, const std::string& name) {
        int digits = s_AsManyAsNeeded;
        ReadWords(words, false, [](char, bool) {}, [&](const std::string& inside) {
            std::string shown = inside;
            const int shownDigits = SplitOffDigits(shown);
            if (shown == name)
                digits = shownDigits;

            return shown.find('{') == std::string::npos;
        });

        return digits;
    }

    void Text::ReportNoNumber(const std::string& count) const {
        std::string problem = LogStr::NeedsCount;
        if (!count.empty())
            problem = count + (m_Values.contains(count) ? LogStr::NotANumber : LogStr::NoSuchValue);

        if (IsFirstTime(m_ID + problem))
            LOG_ERR("[Text] The words of the ID %s have forms for a number, but %s. Those of Other are shown\n", m_ID.c_str(), problem.c_str());
    }

    // The number counts as Other shows it, because it is 1 lap, but 1.0 laps
    const std::string& Text::ChooseForm(const FoundWords& found) const {
        if (!found.FromTable || found.FromTable->WordsByForm.empty())
            return *found.Words;

        const bool isOnlyValue = found.Count->empty() && m_Values.size() == 1;
        const auto counted = isOnlyValue ? m_Values.begin() : m_Values.find(*found.Count);
        const std::optional<std::string> number = counted != m_Values.end() ? counted->second.WriteIfNumber(FindShownDigits(*found.Words, counted->first)) : std::nullopt;
        if (!number) {
            ReportNoNumber(isOnlyValue ? counted->first : *found.Count);
            return *found.Words;
        }

        const std::map<PluralForm, std::string>& forms = found.FromTable->WordsByForm;
        const auto form = forms.find(PluralRules::FindForm(found.FromTable->LanguageCode, *number));
        return form != forms.end() ? form->second : *found.Words;
    }

    // Words without values and without an ID stay exactly as they are
    std::string Text::FillIn(bool isRichText) const {
        if (m_ID.empty() && m_Values.empty())
            return m_Words;

        const FoundWords found = m_ID.empty() ? FoundWords { &m_Words } : TextTables::FindWords(m_ID, m_Words);
        if (!found.Words)
            return isRichText ? DoubleSigns(m_ID) : m_ID;

        const std::string& words = ChooseForm(found);

        std::string filled;
        const auto addLetter = [&](char letter, bool isDoubled) { filled.append(isDoubled && isRichText ? 2 : 1, letter); };

        const auto addName = [&](const std::string& inside) {
            std::string name = inside;
            const int digits = SplitOffDigits(name);

            if (const auto value = m_Values.find(name); value != m_Values.end()) {
                if (isRichText)
                    DoubleLastSign(filled);

                filled += isRichText ? value->second.GetRichText(digits) : value->second.Get(digits);
                if (isRichText && IsFirstTime(name) && IsPrompt(name))
                    LOG_WRN("[Text] {%s} in %s is a value and also an action or input. The value is shown\n", name.c_str(), DescribeWords(m_ID, words).c_str());

                return true;
            }

            if (IsPrompt(name)) {
                filled += "{" + inside + "}";
                return true;
            }

            filled.append(isRichText ? 2 : 1, '{');
            if (name.find('{') == std::string::npos)
                ReportUnknownName(name, words);

            return false;
        };

        ReadWords(words, isRichText, addLetter, addName);
        return filled;
    }

    // Those in braces that have to be an action or an input, also in the texts among the values
    std::vector<NameInText> Text::FindNamesWithoutValue() const {
        std::vector<std::string> valueNames;
        for (const auto& [name, value] : m_Values)
            valueNames.push_back(name);

        std::vector<NameInText> names;
        ReadWords(m_Words, true, [](char, bool) {}, [&](const std::string& inside) {
            std::string name = inside;
            SplitOffDigits(name);
            if (m_Values.count(name) > 0)
                return true;

            if (name.find('{') != std::string::npos)
                return false;

            names.push_back({ name, inside, valueNames });
            return true;
        });

        for (const auto& [name, value] : m_Values) {
            if (const Ref<Text>* text = std::get_if<Ref<Text>>(&value.m_Value)) {
                const std::vector<NameInText> inValue = (*text)->FindNamesWithoutValue();
                names.insert(names.end(), inValue.begin(), inValue.end());
            }
        }

        return names;
    }

    // For the words of every language, because the player can change it while they are shown
    Text Text::WithValues(const FindValue& findValue, const std::vector<std::string>& knownNames) const {
        Text filled = *this;
        for (auto& [name, value] : filled.m_Values) {
            if (const Ref<Text>* text = std::get_if<Ref<Text>>(&value.m_Value))
                value = TextValue((*text)->WithValues(findValue, knownNames));
        }

        WordsInAllLanguages all = m_ID.empty() ? WordsInAllLanguages() : TextTables::GetWordsInAllLanguages(m_ID);
        all.Words.push_back(m_Words);
        for (const std::string& words : all.Words) {
            for (const NameInText& inside : Text(words).FindNamesWithoutValue()) {
                if (filled.m_Values.contains(inside.Name))
                    continue;

                if (const std::optional<TextValue> value = findValue(inside.Name))
                    filled.m_Values.insert({ inside.Name, *value });
                else if (!IsPrompt(inside.Name))
                    ReportUnknownName(inside.Name, words, knownNames);
            }
        }

        const std::optional<TextValue> counted = all.Count.empty() ? std::nullopt : findValue(all.Count);
        if (counted)
            filled.m_Values.insert({ all.Count, *counted });

        return filled;
    }

    void Text::ReportUnknownName(const std::string& name, const std::string& words, const std::vector<std::string>& knownNames) const {
        const std::string where = DescribeWords(m_ID, words);
        if (!IsFirstTime(where + name))
            return;

        std::vector<std::string> names = Actions::GetKnownNames();
        names.insert(names.end(), knownNames.begin(), knownNames.end());
        for (const auto& [known, value] : m_Values)
            names.push_back(known);

        LOG_ERR("[Text] {%s} in %s is no value, action or input. Did you mean {%s}?\n", name.c_str(), where.c_str(), InputPrompts::FindSimilarName(name, names).c_str());
    }

    void Text::Save(YAML::Node& data) const {
        if (m_ID.empty() && m_Values.empty()) {
            data = m_Words;
            return;
        }

        data = YAML::Node(YAML::NodeType::Map);
        if (!m_ID.empty())
            data[Str::ID] = m_ID;
        if (!m_Words.empty() || m_ID.empty())
            data[Str::Text] = m_Words;

        for (const auto& [name, value] : m_Values)
            data[Str::Values][name] = value.Save();
    }

    void Text::Load(const YAML::Node& data) {
        if (data.IsMap()) {
            *this = LoadMap(data);
            return;
        }

        if (!data.IsScalar() && !IsMissing(data))
            throw YAML::RepresentationException(data.Mark(), LogStr::WrongForm);

        *this = Text(ReadText(data));
    }

    Text Text::LoadMap(const YAML::Node& data) {
        Text loaded;
        for (const auto& entry : data) {
            const std::string key = ReadText(entry.first);
            const YAML::Node& saved = entry.second;

            if (key == Str::ID)
                loaded.m_ID = ReadText(saved);
            else if (key == Str::Text)
                loaded.m_Words = ReadText(saved);
            else if (key == Str::Values)
                loaded.m_Values = LoadValues(saved);
            else
                throw YAML::RepresentationException(entry.first.Mark(), key + LogStr::UnknownKey + FindClosest(key, { Str::ID, Str::Text, Str::Values }));

            if (key == Str::ID && loaded.m_ID.empty())
                throw YAML::RepresentationException(saved.Mark(), LogStr::WrongID);
            if (key == Str::Text && !saved.IsScalar() && !IsMissing(saved))
                throw YAML::RepresentationException(saved.Mark(), LogStr::WrongWords);
        }

        if (!data[Str::ID] && !data[Str::Text])
            throw YAML::RepresentationException(data.Mark(), LogStr::WrongForm);

        return loaded;
    }

    TextValues Text::LoadValues(const YAML::Node& saved) {
        if (!saved.IsMap() && !IsMissing(saved))
            throw YAML::RepresentationException(saved.Mark(), LogStr::WrongValues);

        TextValues values;
        for (const auto& entry : saved) {
            const std::string name = ReadText(entry.first);
            if (name.empty())
                throw YAML::RepresentationException(entry.first.Mark(), LogStr::WrongValues);

            values.insert({ name, TextValue::Load(entry.second) });
        }

        return values;
    }
}
