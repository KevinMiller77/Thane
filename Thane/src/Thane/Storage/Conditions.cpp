#include "Conditions.h"

#include <algorithm>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Storage/VariablesYAML.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>

namespace Thane {
    static constexpr char s_SpaceAfterSign = ' ';
    static constexpr char s_Comment[] = " #";
    static constexpr char s_Quotes[] = "\"'";

    LogStr( WrongForm,   "conditions are a map such as { Gold: \">= 20\" }, or a list of them if one is enough" );
    LogStr( NoName,      "the name of a variable is a word" );
    LogStr( Twice,       " is there twice. In one map each name counts once" );
    LogStr( NoValue,     " needs a value, such as 20, \">= 20\" or true" );
    LogStr( NoTag,       "a ! in front of a whole condition isn't known. Not equal stands in front of the value, such as { PitStop: \"!= true\" }" );
    LogStr( NoSign,      " begins with no known sign, such as >= or !=. A text that begins like that is written '== \"=a\"'" );
    LogStr( CutOff,      " has a # in it, and what follows would be cut off. Put quotes around the text after the sign, such as '!= \"Team #1\"'" );
    LogStr( AfterQuotes, " has more after the closing quote. Put quotes around all of the text after the sign, such as '!= \"Big Joe\"'" );
    LogStr( NoQuotes,    " needs quotes around a value that begins with !, such as \"!= 20\"" );
    LogStr( Unknown,     " isn't a known variable" );
    LogStr( NoList,      ". Files can only use what a data table with Row: KnownVariable lists, and what Dialogues::AddQuestion adds" );
    LogStr( Is,          " is " );
    LogStr( ComparedTo,  ", and can't be compared with " );
    LogStr( OnlyNumbers, ": only numbers can be greater or less" );

    static bool IsNumber(const Variables::Value& value) {
        return std::holds_alternative<int>(value) || std::holds_alternative<float>(value);
    }

    static float GetNumber(const Variables::Value& value) {
        const int* whole = std::get_if<int>(&value);
        return whole ? (float)*whole : std::get<float>(value);
    }

    static bool IsSameKind(const Variables::Value& one, const Variables::Value& other) {
        return one.index() == other.index() || (IsNumber(one) && IsNumber(other));
    }

    static bool AsksForOrder(Compare op) {
        return op != Compare::Equal && op != Compare::NotEqual;
    }

    static bool IsConditionTrue(const Condition& condition, const std::optional<Variables::Value>& value) {
        if (!value || !IsSameKind(*value, condition.Value))
            return false;

        const int* whole = std::get_if<int>(&*value);
        const int* wantedWhole = std::get_if<int>(&condition.Value);
        if (whole && wantedWhole)
            return IsComparisonTrue(*whole, condition.Op, *wantedWhole);
        if (IsNumber(*value))
            return IsComparisonTrue(GetNumber(*value), condition.Op, GetNumber(condition.Value));

        const bool isEqual = *value == condition.Value;
        return !AsksForOrder(condition.Op) && isEqual == (condition.Op == Compare::Equal);
    }

    // Without conditions it is true. One that has a mistake is false, whatever its sign is
    bool Conditions::AreTrue(const FindValue& findValue) const {
        return m_OneOf.empty() || std::any_of(m_OneOf.begin(), m_OneOf.end(), [&](const AllOf& all) {
            return std::all_of(all.begin(), all.end(), [&](const Condition& condition) { return IsConditionTrue(condition, findValue(condition.Name)); });
        });
    }

    // Also if only one of several has nothing in it, because one that is true is enough
    bool Conditions::AreAlwaysTrue() const {
        return m_OneOf.empty() || std::any_of(m_OneOf.begin(), m_OneOf.end(), [](const AllOf& all) { return all.empty(); });
    }

    // It has to be true too, beside each of those that are there
    void Conditions::Add(const std::string& name, Compare op, const Variables::Value& value) {
        if (m_OneOf.empty())
            m_OneOf.emplace_back();

        for (AllOf& all : m_OneOf)
            all.push_back({ name, op, value });
    }

    // Empty if a file can keep all of them. Add takes what Load refuses
    std::string Conditions::FindSaveProblem() const {
        for (const AllOf& all : m_OneOf) {
            std::set<std::string> names;
            for (const Condition& condition : all) {
                if (condition.Name.empty())
                    return LogStr::NoName;
                if (!names.insert(condition.Name).second)
                    return condition.Name + LogStr::Twice;
            }
        }

        return "";
    }

    std::string Conditions::DescribeUnknown(const std::string& name, const KnownNames& valuesByKnownName) {
        std::vector<std::string> names;
        for (const auto& [known, value] : valuesByKnownName)
            names.push_back(known);

        return name + LogStr::Unknown + (names.empty() ? LogStr::NoList : SuggestClosest(name, names));
    }

    // Empty if they can be compared
    static std::string DescribeOtherKind(const Condition& condition, const Variables::Value& value) {
        return IsSameKind(value, condition.Value) ? "" : condition.Name + LogStr::Is + Variables::DescribeKind(value) + LogStr::ComparedTo + Variables::DescribeKind(condition.Value);
    }

    // For a value that is only there while the game runs. Empty if there is nothing wrong
    std::string Conditions::DescribeWrongKind(const std::string& name, const Variables::Value& value) const {
        for (const AllOf& all : m_OneOf) {
            for (const Condition& condition : all) {
                const std::string problem = condition.Name == name ? DescribeOtherKind(condition, value) : "";
                if (!problem.empty())
                    return problem;
            }
        }

        return "";
    }

    // A known name without a value is one whose kind can't be told, so only its name is checked
    std::vector<FileMistake> Conditions::FindMistakes(const KnownNames& valuesByKnownName) const {
        std::vector<FileMistake> mistakes;
        for (const AllOf& all : m_OneOf) {
            for (const Condition& condition : all) {
                const auto known = valuesByKnownName.find(condition.Name);
                if (known == valuesByKnownName.end())
                    mistakes.push_back({ condition.Line, DescribeUnknown(condition.Name, valuesByKnownName) });
                else if (known->second && !IsSameKind(*known->second, condition.Value))
                    mistakes.push_back({ condition.Line, DescribeOtherKind(condition, *known->second) });
                else if (AsksForOrder(condition.Op) && !IsNumber(condition.Value))
                    mistakes.push_back({ condition.Line, condition.Name + LogStr::OnlyNumbers });
            }
        }

        return mistakes;
    }

    // The longest sign, because > also begins >=
    static std::optional<Compare> FindSignAtStart(const std::string& text) {
        std::optional<Compare> found;
        for (const auto& [op, sign] : GetCompareSigns()) {
            const bool isLonger = !found || sign.size() > GetCompareSigns().at(*found).size();
            if (text.starts_with(sign) && isLonger)
                found = op;
        }

        return found;
    }

    static bool BeginsLikeSign(const std::string& text) {
        return text.starts_with('=') || text.starts_with('!') || FindSignAtStart(text);
    }

    // In a list, because alone YAML reads only the first value and drops the rest without an error
    static bool IsOneValue(const std::string& text) {
        try {
            return YAML::Load("[" + text + "]").size() == 1;
        } catch (const YAML::Exception&) {
            return false;
        }
    }

    // The quotes around all of it don't protect what follows the sign
    static void CheckAfterSign(const std::string& name, const std::string& text, const YAML::Node& where) {
        const size_t start = text.find_first_not_of(s_SpaceAfterSign);
        if (start == std::string::npos)
            return;

        const bool isInQuotes = std::string(s_Quotes).find(text[start]) != std::string::npos;
        if (isInQuotes && !IsOneValue(text))
            throw YAML::RepresentationException(where.Mark(), name + LogStr::AfterQuotes);
        if (isInQuotes)
            return;

        if (text[start] == '=')
            throw YAML::RepresentationException(where.Mark(), name + LogStr::NoSign);
        if (text.find(s_Comment) != std::string::npos)
            throw YAML::RepresentationException(where.Mark(), name + LogStr::CutOff);
    }

    // What follows a sign is read as if it stood alone, so "== \"20\"" is a text
    static YAML::Node ReadAfterSign(const std::string& text, const YAML::Node& where) {
        try {
            return YAML::Load(text);
        } catch (const YAML::Exception& error) {
            throw YAML::RepresentationException(where.Mark(), error.msg);
        }
    }

    static Condition LoadVariableCondition(const YAML::Node& name, const YAML::Node& saved) {
        Condition condition;
        condition.Name = ReadText(name);
        condition.Line = GetLineInFile(name);
        if (condition.Name.empty())
            throw YAML::RepresentationException(name.Mark(), LogStr::NoName);
        if (HasOwnTag(name))
            throw YAML::RepresentationException(name.Mark(), LogStr::NoTag);

        YAML::Node value = saved;
        if (const std::optional<Compare> op = FindSignAtStart(ReadText(saved))) {
            condition.Op = *op;
            const std::string text = saved.Scalar().substr(GetCompareSigns().at(*op).size());
            CheckAfterSign(condition.Name, text, saved);
            value.reset(ReadAfterSign(text, saved));
        } else if (BeginsLikeSign(ReadText(saved))) {
            throw YAML::RepresentationException(saved.Mark(), condition.Name + LogStr::NoSign);
        }

        if (HasOwnTag(saved) || HasOwnTag(value))
            throw YAML::RepresentationException(saved.Mark(), condition.Name + LogStr::NoQuotes);

        const std::optional<Variables::Value> read = ReadVariable(value);
        if (!read)
            throw YAML::RepresentationException(saved.Mark(), condition.Name + LogStr::NoValue);

        condition.Value = *read;
        return condition;
    }

    static std::vector<Condition> LoadAllOf(const YAML::Node& saved) {
        if (!saved.IsMap())
            throw YAML::RepresentationException(saved.Mark(), LogStr::WrongForm);
        if (HasOwnTag(saved))
            throw YAML::RepresentationException(saved.Mark(), LogStr::NoTag);

        std::vector<Condition> all;
        std::set<std::string> names;
        for (const auto& entry : saved) {
            all.push_back(LoadVariableCondition(entry.first, entry.second));
            if (!names.insert(all.back().Name).second)
                throw YAML::RepresentationException(entry.first.Mark(), all.back().Name + LogStr::Twice);
        }

        return all;
    }

    void Conditions::Load(const YAML::Node& data) {
        const bool isTagged = (data.IsMap() || data.IsSequence()) && HasOwnTag(data);
        if (isTagged)
            throw YAML::RepresentationException(data.Mark(), LogStr::NoTag);

        std::vector<AllOf> loaded;
        if (data.IsSequence()) {
            for (const YAML::Node& all : data)
                loaded.push_back(LoadAllOf(all));
        } else if (data.size() > 0 || !data.IsMap()) {
            loaded.push_back(LoadAllOf(data));
        }

        m_OneOf = std::move(loaded);
    }

    static YAML::Node SaveVariableCondition(const Condition& condition) {
        const YAML::Node value = YAML::convert<Variables::Value>::encode(condition.Value);
        const bool looksLikeSign = value.IsScalar() && BeginsLikeSign(value.Scalar());
        if (condition.Op == Compare::Equal && !looksLikeSign)
            return value;

        YAML::Emitter written;
        written << YAML::Flow;
        if (std::holds_alternative<std::string>(condition.Value))
            written << YAML::DoubleQuoted << value.Scalar();
        else
            written << value;

        return YAML::Node(GetCompareSigns().at(condition.Op) + s_SpaceAfterSign + written.c_str());
    }

    void Conditions::Save(YAML::Node& data) const {
        std::vector<YAML::Node> saved;
        for (const AllOf& all : m_OneOf) {
            YAML::Node& map = saved.emplace_back(YAML::NodeType::Map);
            for (const Condition& condition : all)
                map[condition.Name] = SaveVariableCondition(condition);
        }

        if (saved.empty())
            data = YAML::Node(YAML::NodeType::Map);
        else if (saved.size() == 1)
            data = saved[0];
        else
            data = saved;
    }
}
