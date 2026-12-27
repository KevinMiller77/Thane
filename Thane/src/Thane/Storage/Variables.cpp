#include "VariablesYAML.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    static constexpr char s_WholeNumber[] = "-0123456789";
    static constexpr char s_PointZero[]   = ".0";

    LogStr( TrueOrFalse,  "true or false" );
    LogStr( Whole,        "a whole number" );
    LogStr( Number,       "a number" );
    LogStr( Text,         "a text" );
    LogStr( TwoNumbers,   "a Vec2f" );
    LogStr( ThreeNumbers, "a Vec3f" );
    static constexpr const char* s_KindNames[] = { LogStr::TrueOrFalse, LogStr::Whole, LogStr::Number, LogStr::Text, LogStr::TwoNumbers, LogStr::ThreeNumbers };
    static_assert(std::size(s_KindNames) == std::variant_size_v<Variables::Value>);

    void Variables::Set(const std::string& name, const Value& value) {
        const std::map<std::string, Value>::node_type before = m_Values.extract(name);
        const Value& now = m_Values.insert({ name, value }).first->second;

        if (m_Watcher.Call)
            m_Watcher.Call(name, before ? &before.mapped() : nullptr, &now);
    }

    void Variables::Remove(const std::string& name) {
        const std::map<std::string, Value>::node_type before = m_Values.extract(name);
        if (before && m_Watcher.Call)
            m_Watcher.Call(name, &before.mapped(), nullptr);
    }

    std::vector<std::string> Variables::GetNames() const {
        std::vector<std::string> names;
        for (const auto& [name, value] : m_Values)
            names.push_back(name);

        return names;
    }

    const Variables::Value* Variables::Find(const std::string& name) const {
        auto value = m_Values.find(name);
        return value != m_Values.end() ? &value->second : nullptr;
    }

    const Variables::Value* Variables::FindValue(const std::string& name) const {
        return Find(name);
    }

    const char* Variables::DescribeKind(const Value& value) {
        return s_KindNames[value.index()];
    }

    bool Variables::IsNumber(const Value& value) {
        return std::holds_alternative<int>(value) || std::holds_alternative<float>(value);
    }

    float Variables::GetNumber(const Value& value) {
        const int* whole = std::get_if<int>(&value);
        return whole ? (float)*whole : std::get<float>(value);
    }

    template<typename Wide, typename T>
    static T AddUpToLimit(T one, T other) {
        return (T)std::clamp<Wide>((Wide)one + other, (std::numeric_limits<T>::lowest)(), (std::numeric_limits<T>::max)());
    }

    // Nothing if one of them isn't a number. It stops at the largest and the smallest one there is, or a whole number would start again below zero
    std::optional<Variables::Value> Variables::AddUp(const Value& one, const Value& other) {
        if (!IsNumber(one) || !IsNumber(other))
            return std::nullopt;

        const int* whole = std::get_if<int>(&one);
        const int* otherWhole = std::get_if<int>(&other);
        if (whole && otherWhole)
            return AddUpToLimit<int64_t>(*whole, *otherWhole);

        return AddUpToLimit<double>(GetNumber(one), GetNumber(other));
    }

    void Variables::ReportWrongKind(const std::string& name, const Value& value, const Value& wanted) {
        static std::set<std::string> s_Reported;
        if (s_Reported.insert(name).second)
            LOG_ERR("[Storage] The value %s is %s, but was asked for as %s\n", name.c_str(), DescribeKind(value), DescribeKind(wanted));
    }

    template<typename T>
    static std::optional<Variables::Value> ReadKind(const YAML::Node& saved) {
        T value;
        return YAML::convert<T>::decode(saved, value) ? std::optional<Variables::Value>(value) : std::nullopt;
    }

    static std::optional<Variables::Value> ParseVariable(const YAML::Node& saved) {
        if (saved.IsSequence())
            return saved.size() == 2 ? ReadKind<Vec2f>(saved) : ReadKind<Vec3f>(saved);
        if (!saved.IsScalar())
            return std::nullopt;

        if (IsMarkedAsText(saved))
            return saved.Scalar();

        std::optional<Variables::Value> value = ReadKind<int>(saved);
        if (!value)
            value = ReadKind<float>(saved);
        if (!value)
            value = ReadKind<bool>(saved);

        return value ? value : saved.Scalar();
    }

    // Nothing if it is missing or broken. A list of two words throws in between, because two values are a Vec2f
    std::optional<Variables::Value> ReadVariable(const YAML::Node& saved) {
        try {
            return IsMissing(saved) ? std::nullopt : ParseVariable(saved);
        } catch (const YAML::Exception&) {
            return std::nullopt;
        }
    }

    // 3.0 and not 3, or it would come back as a whole number
    static YAML::Node SaveNumber(float number) {
        std::string text = YAML::Node(TinyToZero(number)).Scalar();
        bool looksWhole = text.find_first_not_of(s_WholeNumber) == std::string::npos;

        return YAML::Node(looksWhole ? text + s_PointZero : text);
    }

    // A text like 12 or true is marked as one, or it would come back as something else
    static YAML::Node SaveString(const std::string& text) {
        YAML::Node saved(text);
        std::optional<Variables::Value> read = ParseVariable(saved);
        if (!std::holds_alternative<std::string>(*read))
            MarkAsText(saved);

        return saved;
    }

    static YAML::Node SaveVariable(const Variables::Value& value) {
        return std::visit([](const auto& held) {
            using Kind = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<Kind, float>)
                return SaveNumber(held);
            else if constexpr (std::is_same_v<Kind, std::string>)
                return SaveString(held);
            else
                return YAML::Node(held);
        }, value);
    }

    YAML::Node Variables::Save() const {
        YAML::Node saved(YAML::NodeType::Map);
        for (const auto& [name, value] : m_Values)
            saved.force_insert(name, SaveVariable(value));

        return saved;
    }

    Variables Variables::Load(const YAML::Node& saved) {
        Variables variables;
        if (!IsMissing(saved) && !saved.IsMap())
            LOG_ERR("[Storage] The saved values are broken, so none of them load\n");
        if (!saved || !saved.IsMap())
            return variables;

        for (const auto& entry : saved) {
            std::string name = entry.first.Scalar();
            if (const std::optional<Value> value = ReadVariable(entry.second))
                variables.Set(name, *value);
            else
                LOG_ERR("[Storage] The value %s is broken, so it is left out\n", name.c_str());
        }

        return variables;
    }
}

namespace YAML {
    Node convert<Thane::Variables::Value>::encode(const Thane::Variables::Value& value) {
        return Thane::SaveVariable(value);
    }

    bool convert<Thane::Variables::Value>::decode(const Node& saved, Thane::Variables::Value& value) {
        const std::optional<Thane::Variables::Value> loaded = Thane::ParseVariable(saved);
        if (loaded)
            value = *loaded;

        return loaded.has_value();
    }
}
