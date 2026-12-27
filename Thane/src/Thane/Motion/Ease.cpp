#include "Ease.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <iterator>
#include <system_error>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Math/Math.h>
#include <Storage/FieldsYAML.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    LogStr( StepsBegin, "Steps(" );
    LogStr( StepsEnd,   ")" );
    LogStr( NameTaken,  "the name is taken" );
    LogStr( NoFunction, "it has no function" );

    static constexpr float s_BackOvershoot = 1.70158f;
    static constexpr float s_BackOvershootBothWays = 1.525f;
    static constexpr float s_ElasticPeriod = 0.3f;
    static constexpr float s_ElasticPeriodBothWays = 0.45f;

    struct RegisteredEase {
        std::string Name;
        OwnedFunction<float(float)> Function;
        bool IsReported = false;
    };

    static std::vector<RegisteredEase>& GetRegistered() {
        static std::vector<RegisteredEase> s_Registered;
        return s_Registered;
    }

    // One without a function that can be called is Linear, and only holds its name
    static int FindOrAddRegistered(const std::string& name) {
        std::vector<RegisteredEase>& all = GetRegistered();
        const auto found = std::find_if(all.begin(), all.end(), [&](const RegisteredEase& ease) { return ease.Name == name; });
        if (found != all.end())
            return (int)(found - all.begin());

        all.push_back({ name });
        return (int)all.size() - 1;
    }

    static float ApplyRegistered(int number, float part) {
        RegisteredEase& ease = GetRegistered()[number];
        if (ease.Function)
            return ease.Function(part);

        if (!std::exchange(ease.IsReported, true))
            LOG_ERR("[Motion] The easing %s is Linear now, because the script that gave its function is gone. Register it once, where the game starts\n", ease.Name.c_str());

        return part;
    }

    static float GetOutBounce(float part) {
        constexpr float height = 7.5625f, width = 2.75f;
        for (const auto& [end, middle, bottom] : { std::array { 1.0f, 0.0f, 0.0f }, std::array { 2.0f, 1.5f, 0.75f }, std::array { 2.5f, 2.25f, 0.9375f } }) {
            if (part < end / width)
                return height * (part - middle / width) * (part - middle / width) + bottom;
        }

        const float last = part - 2.625f / width;
        return height * last * last + 0.984375f;
    }

    static float GetInElastic(float part, float period) {
        return -std::pow(2.0f, 10.0f * part - 10.0f) * std::sin((part - 1.0f - period / 4.0f) * 2.0f * MATH_PI / period);
    }

    static float GetInBack(float part, float overshoot) {
        return part * part * ((overshoot + 1.0f) * part - overshoot);
    }

    Ease Ease::Steps(int count) {
        if (count < 1)
            LOG_ERR("[Motion] Ease::Steps(%d) has no step, so it is taken as 1\n", count);

        return { Shape::Steps, Way::None, std::max(count, 1) };
    }

    // A name is free again when its function is gone. What has it already then uses the new one
    Ease Ease::Register(const std::string& name, const OwnedFunction<float(float)>& function) {
        const std::optional<Ease> known = Find(name);
        if (known || !function) {
            LOG_ERR("[Motion] The easing %s can't be registered, because %s\n", name.c_str(), known ? LogStr::NameTaken : LogStr::NoFunction);
            return known.value_or(Linear);
        }

        const int number = FindOrAddRegistered(name);
        GetRegistered()[number] = { name, function };

        return { Shape::Registered, Way::None, number };
    }

    // The names stay, because an Ease only knows its number. Out of the list first, because what a function has captured can register one when it goes
    void Ease::ForgetFunctions() {
        std::vector<OwnedFunction<float(float)>> forgotten;
        for (RegisteredEase& ease : GetRegistered())
            forgotten.push_back(std::exchange(ease.Function, {}));
    }

    // Exact at both ends, whatever the formula rounds to
    float Ease::Apply(float part) const {
        if (part <= 0.0f || part >= 1.0f)
            return part <= 0.0f ? 0.0f : 1.0f;

        if (m_Shape == Shape::Steps)
            return std::floor(part * (float)m_Number) / (float)m_Number;
        if (m_Shape == Shape::Registered)
            return ApplyRegistered(m_Number, part);

        const bool isSecondHalf = m_Way == Way::InOut && part >= 0.5f;
        if (m_Way == Way::Out || isSecondHalf)
            return 1.0f - (isSecondHalf ? ApplyIn(2.0f - 2.0f * part) * 0.5f : ApplyIn(1.0f - part));

        return m_Way == Way::InOut ? ApplyIn(2.0f * part) * 0.5f : ApplyIn(part);
    }

    // The slow start. The other ways are made from it by turning it around
    float Ease::ApplyIn(float part) const {
        const bool isBothWays = m_Way == Way::InOut;
        switch (m_Shape) {
            case Shape::Sine:    return 1.0f - std::cos(part * MATH_PI * 0.5f);
            case Shape::Quad:    return part * part;
            case Shape::Cubic:   return part * part * part;
            case Shape::Quart:   return part * part * part * part;
            case Shape::Expo:    return std::pow(2.0f, 10.0f * part - 10.0f);
            case Shape::Back:    return GetInBack(part, isBothWays ? s_BackOvershoot * s_BackOvershootBothWays : s_BackOvershoot);
            case Shape::Elastic: return GetInElastic(part, isBothWays ? s_ElasticPeriodBothWays : s_ElasticPeriod);
            case Shape::Bounce:  return 1.0f - GetOutBounce(1.0f - part);
            default:             return part;
        }
    }

    std::string Ease::GetName() const {
        if (m_Shape == Shape::Registered)
            return GetRegistered()[m_Number].Name;
        if (m_Shape == Shape::Steps)
            return LogStr::StepsBegin + std::to_string(m_Number) + LogStr::StepsEnd;

        const std::string shape = GetEnumNames<Shape>().at(m_Shape);
        return m_Way == Way::None ? shape : GetEnumNames<Way>().at(m_Way) + shape;
    }

    std::vector<Ease> Ease::GetNamed() {
        std::vector<Ease> named = { Linear };
        for (Shape shape : { Shape::Sine, Shape::Quad, Shape::Cubic, Shape::Quart, Shape::Expo, Shape::Back, Shape::Elastic, Shape::Bounce }) {
            for (Way way : { Way::In, Way::Out, Way::InOut })
                named.push_back({ shape, way });
        }

        for (size_t i = 0; i < GetRegistered().size(); i++) {
            if (GetRegistered()[i].Function)
                named.push_back({ Shape::Registered, Way::None, (int)i });
        }

        return named;
    }

    std::optional<Ease> Ease::Find(const std::string& name) {
        int count = 0;
        const bool hasCount = name.starts_with(LogStr::StepsBegin) && std::from_chars(name.data() + std::size(LogStr::StepsBegin) - 1, name.data() + name.size(), count).ec == std::errc();
        if (hasCount && Ease(Shape::Steps, Way::None, count).GetName() == name)
            return Steps(count);

        for (const Ease& ease : GetNamed()) {
            if (ease.GetName() == name)
                return ease;
        }

        return std::nullopt;
    }

    void Ease::Save(YAML::Node& data) const {
        data = SaveValue(GetName());
    }

    // A name that nobody knows is kept, or saving would lose what was meant
    void Ease::Load(const YAML::Node& data) {
        std::string name;
        LoadValue(data, name);

        const std::optional<Ease> found = Find(name);
        if (found) {
            *this = *found;
            return;
        }

        const int number = FindOrAddRegistered(name);
        GetRegistered()[number].IsReported = true;
        *this = Ease(Shape::Registered, Way::None, number);

        std::vector<std::string> names;
        for (const Ease& ease : GetNamed())
            names.push_back(ease.GetName());

        LOG_ERR("[Motion] There is no easing %s, so it is Linear%s\n", name.c_str(), SuggestClosest(name, names).c_str());
    }
}
