#pragma once

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <Storage/KnownVariable.h>

namespace Thane {
    class KnownVariables {
    public:
        static bool IsListed(const std::string& name) { return Find(name) != nullptr; }
        static std::map<std::string, std::optional<Variables::Value>> GetDefaults();
        static std::optional<Variables::Value> GetValue(const std::string& name, const std::string& scene);
        static void SetValue(const std::string& name, const std::string& scene, const Variables::Value& value);
        static void AddToValue(const std::string& name, const std::string& scene, const Variables::Value& amount);

        static void OnChange(const StorageHome& home, const std::string& scene, const std::string& name, const Variables::Value* before, const Variables::Value* now);

        static void SendChangesAfter(const std::function<void()>& replace);
        static void UseNewNames(Variables& loaded);
        static void WarnAboutLoaded(const StorageHome& home, const Variables& values);

        static void Forget();

        static std::optional<Variables::Value> ConvertToKind(const Variables::Value& value, const Variables::Value& usual);

    private:
        using ChangedValues = std::map<std::pair<std::string, std::string>, Variables::Value>;

        static bool HasList();
        static const KnownVariable* Find(const std::string& name);
        static Variables* FindHome(const KnownVariable& variable, const std::string& scene);
        static ChangedValues GetChangedValues();
        static std::set<std::pair<std::string, std::string>> FindDifferent(const ChangedValues& before, const ChangedValues& now);
        static Variables::Value GetUsableValue(const std::string& name, const Variables::Value& usual, const Variables::Value* value);
    };
}
