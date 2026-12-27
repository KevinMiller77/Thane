#include "Conditions.h"

#include <algorithm>
#include <iterator>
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
    LogStr( NoSignInList," has a list, and each one in it needs a sign, such as [ \">= 10\", \"<= 50\" ]" );
    LogStr( Unknown,     " isn't a known variable" );
    LogStr( NoList,      ". Files can only use what a data table with Row: KnownVariable lists, and what Dialogues::AddQuestion adds" );
    LogStr( Is,          " is " );
    LogStr( ComparedTo,  ", and can't be compared with " );
    LogStr( OnlyNumbers, ": only numbers can be greater or less" );

    static bool IsSameKind(const Variables::Value& one, const Variables::Value& other) {
        return one.index() == other.index() || (Variables::IsNumber(one) && Variables::IsNumber(other));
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
        if (Variables::IsNumber(*value))
            return IsComparisonTrue(Variables::GetNumber(*value), condition.Op, Variables::GetNumber(condition.Value));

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

    // It has to be true too, beside those since the last AddOr
    void Conditions::Add(const std::string& name, Compare op, const Variables::Value& value) {
        if (m_OneOf.empty())
            m_OneOf.emplace_back();

        m_OneOf.back().push_back({ name, op, value });
    }

    // It is enough if this one is true, or what was there before
    void Conditions::AddOr(const std::string& name, Compare op, const Variables::Value& value) {
        m_OneOf.push_back({ { name, op, value } });
    }

    // Empty if a file can keep all of them. Add takes what Load refuses
    std::string Conditions::FindSaveProblem() const {
        const auto hasNoName = [](const Condition& condition) { return condition.Name.empty(); };
        const bool isAnyWithout = std::any_of(m_OneOf.begin(), m_OneOf.end(), [&](const AllOf& all) { return std::any_of(all.begin(), all.end(), hasNoName); });

        return isAnyWithout ? LogStr::NoName : "";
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
                else if (AsksForOrder(condition.Op) && !Variables::IsNumber(condition.Value))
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

    // In a list each one counts, such as [ ">= 10", "<= 50" ]. One without any sign is a value, such as a Vec2f
    static std::vector<Condition> LoadConditionsOfOne(const YAML::Node& name, const YAML::Node& saved) {
        const auto hasSign = [](const YAML::Node& one) { return BeginsLikeSign(ReadText(one)) || HasOwnTag(one); };
        if (!saved.IsSequence() || HasOwnTag(saved) || std::none_of(saved.begin(), saved.end(), hasSign))
            return { LoadVariableCondition(name, saved) };

        std::vector<Condition> conditions;
        for (const YAML::Node& one : saved) {
            if (!hasSign(one))
                throw YAML::RepresentationException(one.Mark(), ReadText(name) + LogStr::NoSignInList);

            conditions.push_back(LoadVariableCondition(name, one));
        }

        return conditions;
    }

    static std::vector<Condition> LoadAllOf(const YAML::Node& saved) {
        if (!saved.IsMap())
            throw YAML::RepresentationException(saved.Mark(), LogStr::WrongForm);
        if (HasOwnTag(saved))
            throw YAML::RepresentationException(saved.Mark(), LogStr::NoTag);

        std::vector<Condition> all;
        std::set<std::string> names;
        for (const auto& entry : saved) {
            const std::vector<Condition> conditions = LoadConditionsOfOne(entry.first, entry.second);
            all.insert(all.end(), conditions.begin(), conditions.end());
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

    static YAML::Node SaveWithSign(const Condition& condition) {
        const YAML::Node value = YAML::convert<Variables::Value>::encode(condition.Value);
        YAML::Emitter written;
        written << YAML::Flow;
        if (std::holds_alternative<std::string>(condition.Value))
            written << YAML::DoubleQuoted << value.Scalar();
        else
            written << value;

        return YAML::Node(GetCompareSigns().at(condition.Op) + s_SpaceAfterSign + written.c_str());
    }

    static YAML::Node SaveVariableCondition(const Condition& condition) {
        const YAML::Node value = YAML::convert<Variables::Value>::encode(condition.Value);
        const bool looksLikeSign = value.IsScalar() && BeginsLikeSign(value.Scalar());

        return condition.Op == Compare::Equal && !looksLikeSign ? value : SaveWithSign(condition);
    }

    // All of one name stand together, because a map has each name once
    static YAML::Node SaveAllOf(const std::vector<Condition>& all) {
        YAML::Node map(YAML::NodeType::Map);
        for (const Condition& condition : all) {
            if (map[condition.Name])
                continue;

            std::vector<Condition> ofOne;
            std::copy_if(all.begin(), all.end(), std::back_inserter(ofOne), [&](const Condition& other) { return other.Name == condition.Name; });
            if (ofOne.size() == 1) {
                map[condition.Name] = SaveVariableCondition(condition);
                continue;
            }

            YAML::Node list(YAML::NodeType::Sequence);
            for (const Condition& one : ofOne)
                list.push_back(SaveWithSign(one));
            map[condition.Name] = list;
        }

        return map;
    }

    void Conditions::Save(YAML::Node& data) const {
        std::vector<YAML::Node> saved;
        for (const AllOf& all : m_OneOf)
            saved.push_back(SaveAllOf(all));

        if (saved.empty())
            data = YAML::Node(YAML::NodeType::Map);
        else if (saved.size() == 1)
            data = saved[0];
        else
            data = saved;
    }
}
