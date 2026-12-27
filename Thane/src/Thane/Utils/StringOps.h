#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace Thane{
    bool EndsWith(std::string str1, std::string str2);
    std::string ToLowercase(std::string text);

    size_t GetEditDistance(const std::string& from, const std::string& to);
    std::string FindClosest(const std::string& name, const std::vector<std::string>& names);
    std::string SuggestClosest(const std::string& name, const std::vector<std::string>& names);
}