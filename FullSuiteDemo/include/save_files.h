#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <Thane.h>

namespace Demo {
    Str( Demo  );
    Str( Again );
    Str( Old   );

    struct Progress {
        size_t Step = 0;
        size_t Yes = 0;
        size_t No = 0;
    };

    struct OddValues {
        std::string Quotes;
        std::string Lines;
        std::string Umlauts;
        std::string Nothing;
        std::string Spaces;

        std::string LooksTrue;
        std::string LooksWhole;
        std::string LooksHalf;
        std::string LooksNull;

        bool IsOdd = false;
        int Biggest = 0;
        int Smallest = 0;

        float Tenth = 0.0f;
        float WholeFloat = 0.0f;
        float Huge = 0.0f;

        Thane::Vec2f Two;
        Thane::Vec3f Three;

        bool operator==(const OddValues& other) const = default;
    };

    void RegisterOddValues();
    const OddValues& GetOddValues();

    std::filesystem::path GetSaveFile(const std::string& slot);
    std::string ReadSave(const std::string& slot);
    std::string ReadKeptSave(const std::string& slot);
    void OverwriteSave(const std::string& slot, const std::string& text);
    void RemoveOldSaves();

    std::string Replace(std::string text, const std::string& from, const std::string& to);
    std::string DamageRandomly(std::string text, uint32_t seed);

    std::vector<std::string> DescribeKeptThings();
    bool IsSame(const std::vector<std::string>& before, const std::vector<std::string>& after);
    bool IsSameSave(const std::string& slot, const std::string& other);
    void WreckScene();

    std::vector<Thane::Entity> FindKept();
    Thane::Entity AddKept(const std::string& name, const std::string& sprite, const Thane::Vec2f& place);

    void SetOddValues(Thane::Variables& values);
    bool HasOddValues(const Thane::Variables& values);

    void SetEnvironment(const char* name, const std::string& value);
    Progress GetProgress();
    void SetProgress(const Progress& progress);
    void CloseAndStartAgain(const Progress& progress);
    void CrashAndStartAgain(const Progress& progress);
}
