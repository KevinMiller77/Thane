#include "ChangedFields.h"

#include <algorithm>
#include <string>

namespace Thane {
    static constexpr char s_GoneTag[] = "!Gone";

    static YAML::Node MarkAsGone() {
        YAML::Node gone("");
        gone.SetTag(s_GoneTag);

        return gone;
    }

    static bool IsGone(const YAML::Node& field) {
        return field.Tag() == s_GoneTag;
    }

    static bool HasNamedFields(const YAML::Node& node) {
        return node.IsMap() && std::all_of(node.begin(), node.end(), [](const auto& field) { return field.first.IsScalar(); });
    }

    // What a file has marks a value as plain or in quotes. In code there is no mark, and the value is the same
    static bool HaveSameTag(const YAML::Node& one, const YAML::Node& other) {
        const auto isOwn = [](const std::string& tag) { return !tag.empty() && tag != "?" && tag != "!"; };
        return one.Tag() == other.Tag() || (!isOwn(one.Tag()) && !isOwn(other.Tag()));
    }

    static bool AreEqual(const YAML::Node& one, const YAML::Node& other) {
        if (one.is(other))
            return true;
        if (one.Type() != other.Type() || !HaveSameTag(one, other) || one.size() != other.size())
            return false;
        if (one.IsScalar())
            return one.Scalar() == other.Scalar();

        for (auto left = one.begin(), right = other.begin(); left != one.end(); ++left, ++right) {
            const bool isSame = one.IsMap() ? AreEqual(left->first, right->first) && AreEqual(left->second, right->second) : AreEqual(*left, *right);
            if (!isSame)
                return false;
        }

        return true;
    }

    // What isn't a map of names counts as one field
    std::optional<YAML::Node> FindChangedFields(const YAML::Node& before, const YAML::Node& now) {
        if (AreEqual(before, now))
            return std::nullopt;

        if (!HasNamedFields(before) || !(HasNamedFields(now) || now.IsNull()))
            return YAML::Clone(now);

        YAML::Node changes(YAML::NodeType::Map);
        for (const auto& field : now) {
            std::string name = field.first.Scalar();
            if (!before[name] || !AreEqual(before[name], field.second))
                changes[name] = YAML::Clone(field.second);
        }

        for (const auto& field : before) {
            std::string name = field.first.Scalar();
            if (now.IsNull() || !now[name])
                changes[name] = MarkAsGone();
        }

        return changes.size() > 0 ? std::optional<YAML::Node>(changes) : std::nullopt;
    }

    YAML::Node ApplyChangedFields(const YAML::Node& before, const YAML::Node& changes) {
        if (!HasNamedFields(before) || !HasNamedFields(changes))
            return YAML::Clone(changes);

        YAML::Node now = YAML::Clone(before);
        for (const auto& field : changes) {
            std::string name = field.first.Scalar();
            if (IsGone(field.second))
                now.remove(name);
            else
                now[name] = YAML::Clone(field.second);
        }

        return now;
    }

    bool HasMissingField(const YAML::Node& changes) {
        return changes.IsMap() && std::any_of(changes.begin(), changes.end(), [](const auto& field) { return IsGone(field.second); });
    }
}
