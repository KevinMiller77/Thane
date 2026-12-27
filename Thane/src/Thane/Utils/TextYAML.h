#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

namespace Thane {
    inline bool IsMissing(const YAML::Node& saved) {
        return !saved || saved.IsNull();
    }

    inline std::string ReadText(const YAML::Node& saved) {
        return saved && saved.IsScalar() ? saved.as<std::string>() : "";
    }

    namespace YAMLTags {
        inline constexpr char Text[]   = "tag:yaml.org,2002:str";
        inline constexpr char Quoted[] = "!";
        inline constexpr char Plain[]  = "?";
    }

    inline bool IsMarkedAsText(const YAML::Node& saved) {
        return saved.Tag() == YAMLTags::Text || saved.Tag() == YAMLTags::Quoted;
    }

    inline bool HasOwnTag(const YAML::Node& saved) {
        const std::string& tag = saved.Tag();
        const bool isQuoted = saved.IsScalar() && IsMarkedAsText(saved);
        return !tag.empty() && tag != YAMLTags::Plain && !isQuoted;
    }

    inline void MarkAsText(YAML::Node& saved) {
        saved.SetTag(YAMLTags::Text);
    }
}
