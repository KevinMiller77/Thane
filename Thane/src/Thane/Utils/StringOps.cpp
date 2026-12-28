#include "StringOps.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <numeric>

#include <Core/ThaneCommon.h>

namespace Thane{
    LogStr( DidYouMean, ". Did you mean " );

    std::string ToLowercase(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }

    // Its digits without zeros in front, so the longer one is the bigger number, however long it is
    static std::string TakeNumber(const std::string& text, size_t& place) {
        const auto isDigit = [](unsigned char letter) { return std::isdigit(letter) != 0; };
        const auto end = std::find_if_not(text.begin() + place, text.end(), isDigit);
        const auto start = std::find_if(text.begin() + place, end, [](char digit) { return digit != '0'; });
        place = (size_t)(end - text.begin());

        return std::string(start, end);
    }

    // As a person sorts names: "walk_2" before "walk_10"
    bool ComesBeforeByNumber(const std::string& first, const std::string& second) {
        size_t i = 0, j = 0;
        while (i < first.size() && j < second.size()) {
            const unsigned char a = (unsigned char)first[i], b = (unsigned char)second[j];
            if (std::isdigit(a) && std::isdigit(b)) {
                const std::string number = TakeNumber(first, i), other = TakeNumber(second, j);
                if (number != other)
                    return number.size() != other.size() ? number.size() < other.size() : number < other;

                continue;
            }

            if (a != b)
                return a < b;

            i++;
            j++;
        }

        const bool isFirstOver = i == first.size(), isSecondOver = j == second.size();
        return isFirstOver != isSecondOver ? isFirstOver : first < second;
    }

    bool EndsWith(std::string str1, std::string str2)
    {
        size_t sizeStr1 = str1.size();
        size_t sizeStr2 = str2.size();
        
        if (sizeStr1 == sizeStr2)
        {
            return str1 == str2;
        }
        else if (sizeStr2 > sizeStr1)
        {
            return false;
        }

        std::string cutoff = str1.substr(sizeStr1 - sizeStr2);

        if (cutoff == str2)
        {
            return true;
        }
        return false;
    }

    size_t GetEditDistance(const std::string& from, const std::string& to) {
        std::vector<size_t> row(to.size() + 1);
        std::iota(row.begin(), row.end(), 0);

        for (size_t i = 0; i < from.size(); i++) {
            size_t diagonal = row[0];
            row[0] = i + 1;

            for (size_t j = 0; j < to.size(); j++) {
                size_t changed = diagonal + (from[i] != to[j]);
                diagonal = row[j + 1];
                row[j + 1] = std::min({ changed, row[j] + 1, diagonal + 1 });
            }
        }

        return row.back();
    }

    std::string FindClosest(const std::string& name, const std::vector<std::string>& names) {
        std::string closest;
        size_t closestDistance = SIZE_MAX;

        for (const std::string& candidate : names) {
            size_t distance = GetEditDistance(name, candidate);
            if (distance < closestDistance) {
                closest = candidate;
                closestDistance = distance;
            }
        }

        return closest;
    }

    // The hint at the end of an error, or nothing if there are no names. Capitals make no difference
    std::string SuggestClosest(const std::string& name, const std::vector<std::string>& names) {
        const std::string wanted = ToLowercase(name);
        const auto closest = std::ranges::min_element(names, {}, [&](const std::string& other) { return GetEditDistance(wanted, ToLowercase(other)); });

        return closest == names.end() ? "" : LogStr::DidYouMean + *closest + "?";
    }
}
