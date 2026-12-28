#pragma once

#include <algorithm>
#include <array>
#include <concepts>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Math/MathYAML.h>
#include <Storage/Renames.h>
#include <Storage/SkipBrokenFields.h>
#include <Utils/EnumNames.h>
#include <Utils/Fields.h>
#include <Utils/Logging.h>
#include <Utils/TypeName.h>

namespace Thane {
    template<typename Owner>
    std::type_identity<Owner> GetSaveOwner(void (Owner::*)(YAML::Node&) const);
    template<typename Owner>
    std::type_identity<Owner> GetLoadOwner(void (Owner::*)(const YAML::Node&));

    template<typename T>
    concept HasSave = requires { { GetSaveOwner(&T::Save) } -> std::same_as<std::type_identity<T>>; };
    template<typename T>
    concept HasLoad = requires { { GetLoadOwner(&T::Load) } -> std::same_as<std::type_identity<T>>; };
    template<typename T>
    concept HasOwnSave = HasSave<T> && HasLoad<T>;

    struct SameSaveName { int Save; };
    struct SameLoadName { int Load; };

    template<typename T, typename SameName>
    struct WithSameName : T, SameName {};

    template<typename T>
    consteval bool HasBrokenSave() {
        if constexpr (HasOwnSave<T> || std::is_final_v<T>)
            return false;
        else
            return HasSave<T> || HasLoad<T> || (!requires { &WithSameName<T, SameSaveName>::Save; } && !requires { &WithSameName<T, SameLoadName>::Load; });
    }

    template<typename T>
    concept HasConverter = requires(const T& value, T& loaded, const YAML::Node& data) {
        { YAML::convert<T>::encode(value) } -> std::convertible_to<YAML::Node>;
        { YAML::convert<T>::decode(data, loaded) } -> std::convertible_to<bool>;
    };

    template<typename T>
    concept IsMapType = requires { typename T::key_type; typename T::mapped_type; };

    template<typename T>
    concept IsListType = !std::is_same_v<T, std::string> && requires(T& list, typename T::value_type item) { list.push_back(item); };

    template<typename T>
    constexpr bool IsPairType = false;
    template<typename First, typename Second>
    constexpr bool IsPairType<std::pair<First, Second>> = true;

    template<typename T>
    constexpr bool IsArrayType = false;
    template<typename T, size_t Size>
    constexpr bool IsArrayType<std::array<T, Size>> = true;

    template<typename T>
    constexpr bool IsOptionalType = false;
    template<typename T>
    constexpr bool IsOptionalType<std::optional<T>> = true;

    template<typename T>
    constexpr bool IsAssetRefType = false;
    template<typename T>
    constexpr bool IsAssetRefType<AssetRef<T>> = true;

    template<typename T>
    constexpr bool IsSafeToCopy = std::copyable<T> && (std::is_trivially_copyable_v<T> || std::is_same_v<T, std::string> || IsAssetRefType<T>);

    template<typename T>
    constexpr bool IsByteNumber = std::integral<T> && !std::is_same_v<T, bool> && sizeof(T) == 1;

    template<typename T>
    concept IsNamedEnum = std::is_enum_v<T> && !HasConverter<T>;

    template<typename T>
    constexpr bool AlwaysFalse = false;

    template<typename T>
    YAML::Node SaveValue(const T& value);
    template<typename T>
    void LoadValue(const YAML::Node& saved, T& value);

    inline std::string s_LoadedField;

    class LoadedFieldScope {
    public:
        LoadedFieldScope(std::string_view type, std::string_view field) : m_Outer(s_LoadedField) {
            if (s_LoadedField.empty())
                s_LoadedField = type;

            s_LoadedField += "." + std::string(field);
        }

        ~LoadedFieldScope() { s_LoadedField = m_Outer; }

    private:
        std::string m_Outer;
    };

    inline bool s_ReportsUnknownFields = false;

    class ReportUnknownFieldsScope {
    public:
        ReportUnknownFieldsScope() : m_Outer(std::exchange(s_ReportsUnknownFields, true)) {}
        ~ReportUnknownFieldsScope() { s_ReportsUnknownFields = m_Outer; }

    private:
        bool m_Outer;
    };

    class OtherFileScope {
    public:
        OtherFileScope() : m_OuterField(std::exchange(s_LoadedField, {})), m_OuterReports(std::exchange(s_ReportsUnknownFields, false)), m_OuterSkips(std::exchange(s_SkipsBrokenFields, false)) {}

        ~OtherFileScope() {
            s_LoadedField = m_OuterField;
            s_ReportsUnknownFields = m_OuterReports;
            s_SkipsBrokenFields = m_OuterSkips;
        }

    private:
        std::string m_OuterField;
        bool m_OuterReports;
        bool m_OuterSkips;
    };

    std::string DescribeLine(const YAML::Mark& mark);
    void WarnAboutUnknownValue(const YAML::Node& saved, std::string_view type);
    void ReportBrokenValue(const YAML::Exception& error);
    void ReportNameTwice(const YAML::Node& name, std::string_view type);
    void ReportUnknownFields(const YAML::Node& saved, std::string_view type, const std::vector<std::string>& names, const std::map<std::string, std::string>& renamed);

    template<typename T>
    YAML::Node SaveEnum(T value) {
        const EnumNames<T>& names = GetEnumNames<T>();
        if (auto found = names.find(value); found != names.end())
            return SaveValue(found->second);

        YAML::Node number = SaveValue(static_cast<std::underlying_type_t<T>>(value));

        static bool s_IsWarned = false;
        if (!std::exchange(s_IsWarned, true))
            LOG_WRN("[Storage] %s has no name for %s, so the number is saved. ListEnumNames can give it one\n", std::string(GetCompilerTypeName<T>()).c_str(), number.Scalar().c_str());

        return number;
    }

    template<typename T>
    bool LoadEnum(const YAML::Node& saved, T& value) {
        std::string name;
        LoadValue(saved, name);
        if (FindByName(GetEnumNames<T>(), name, value))
            return true;

        if (auto renamed = s_RenamedValues<T>.find(name); renamed != s_RenamedValues<T>.end()) {
            value = renamed->second;
            return true;
        }

        using Number = std::conditional_t<std::is_signed_v<std::underlying_type_t<T>>, int64_t, uint64_t>;
        Number number = 0;
        if (YAML::convert<Number>::decode(saved, number) && static_cast<Number>(static_cast<T>(number)) == number) {
            value = static_cast<T>(number);
            return true;
        }

        WarnAboutUnknownValue(saved, GetCompilerTypeName<T>());
        return false;
    }

    template<typename T>
    YAML::Node FindSavedField(const YAML::Node& saved, const std::string& name) {
        for (const auto& [oldName, newName] : s_RenamedFields<T>) {
            if (newName == name && saved[oldName])
                return saved[oldName];
        }

        return saved[name];
    }

    template<typename T>
    bool LoadItem(const YAML::Node& saved, T& item) {
        if constexpr (IsNamedEnum<T>) {
            return LoadEnum(saved, item);
        } else if constexpr (IsPairType<T>) {
            if (!saved.IsSequence() || saved.size() != 2)
                throw YAML::TypedBadConversion<T>(saved.Mark());

            bool isFirstKnown = LoadItem(saved[0], item.first);
            return LoadItem(saved[1], item.second) && isFirstKnown;
        } else if constexpr (IsArrayType<T>) {
            if (!saved.IsSequence())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            bool isKnown = true;
            for (size_t i = 0; i < std::min(item.size(), saved.size()); i++)
                isKnown &= LoadItem(saved[i], item[i]);

            return isKnown;
        } else {
            LoadValue(saved, item);
            return true;
        }
    }

    template<typename T>
    YAML::Node SaveValue(const T& value) {
        YAML::Node saved;
        if constexpr (HasOwnSave<T>) {
            value.Save(saved);
        } else if constexpr (IsOptionalType<T>) {
            if (value)
                saved = SaveValue(*value);
        } else if constexpr (IsMapType<T>) {
            saved = YAML::Node(YAML::NodeType::Map);
            for (const auto& [key, item] : value)
                saved.force_insert(SaveValue(key), SaveValue(item));
        } else if constexpr (IsListType<T> || IsArrayType<T>) {
            saved = YAML::Node(YAML::NodeType::Sequence);
            for (const auto& item : value)
                saved.push_back(SaveValue<typename T::value_type>(item));
        } else if constexpr (IsPairType<T>) {
            saved.push_back(SaveValue(value.first));
            saved.push_back(SaveValue(value.second));
        } else if constexpr (IsByteNumber<T>) {
            saved = (int)value;
        } else if constexpr (std::floating_point<T>) {
            saved = TinyToZero(value);
        } else if constexpr (HasConverter<T>) {
            saved = YAML::convert<T>::encode(value);
        } else if constexpr (IsNamedEnum<T>) {
            saved = SaveEnum(value);
        } else if constexpr (HasFields<T>) {
            static_assert(!HasBrokenSave<T>(), "Save and Load of this type don't fit. They are void Save(YAML::Node& data) const and void Load(const YAML::Node& data), both public and in the type itself");

            saved = YAML::Node(YAML::NodeType::Map);
            VisitSavedFields(value, [&](std::string_view name, const auto& field) { saved.force_insert(std::string(name), SaveValue(field)); });
        } else {
            static_assert(AlwaysFalse<T>, "This type can't be saved. Name its fields with Fields( ... ), leave it out with Unsaved( ... ), or give it Save and Load");
        }

        return saved;
    }

    template<typename T>
    void PutBackValue(const YAML::Node& usual, T& value) {
        if constexpr (std::default_initializable<T>) {
            std::destroy_at(&value);
            std::construct_at(&value);
        }

        if (!usual.IsNull())
            LoadValue(usual, value);
    }

    template<typename T>
    void LoadOrKeepValue(const YAML::Node& saved, T& value) {
        constexpr bool IsList = !HasOwnSave<T> && (IsMapType<T> || IsListType<T>);
        constexpr bool CanSwap = std::default_initializable<T> && requires { value.swap(value); };
        constexpr bool IsLoadedInPlace = HasOwnSave<T> || IsList || IsArrayType<T> || IsPairType<T> || HasConverter<T>;

        if constexpr (IsSafeToCopy<T>) {
            const T usual = value;
            try {
                LoadValue(saved, value);
            } catch (const YAML::Exception&) {
                value = usual;
                throw;
            }
        } else if constexpr (IsList && CanSwap) {
            T usual {};
            value.swap(usual);
            try {
                LoadValue(saved, value);
            } catch (const YAML::Exception&) {
                value.swap(usual);
                throw;
            }
        } else if constexpr (IsLoadedInPlace) {
            const YAML::Node usual = SaveValue(value);
            try {
                LoadValue(saved, value);
            } catch (const YAML::Exception&) {
                PutBackValue(usual, value);
                throw;
            }
        } else {
            LoadValue(saved, value);
        }
    }

    template<typename T>
    void LoadValue(const YAML::Node& saved, T& value) {
        if constexpr (HasOwnSave<T>) {
            try {
                value.Load(saved);
            } catch (const YAML::Exception&) {
                throw;
            } catch (const std::exception& error) {
                throw YAML::Exception(saved.Mark(), error.what());
            }
        } else if constexpr (IsOptionalType<T>) {
            typename T::value_type item = value.value_or(typename T::value_type {});
            if (saved.IsNull())
                value.reset();
            else if (LoadItem(saved, item))
                value = std::move(item);
        } else if constexpr (IsMapType<T>) {
            if (!saved.IsMap())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value.clear();
            for (const auto& entry : saved) {
                typename T::key_type key {};
                typename T::mapped_type item {};
                const bool isKeyKnown = LoadItem(entry.first, key);

                if constexpr (requires { value.find(key) != value.end(); }) {
                    const bool isTwice = s_ReportsUnknownFields && isKeyKnown && value.find(key) != value.end();
                    if (isTwice) {
                        ReportNameTwice(entry.first, GetCompilerTypeName<T>());
                        continue;
                    }
                }

                if (isKeyKnown && LoadItem(entry.second, item))
                    value[key] = std::move(item);
            }
        } else if constexpr (IsListType<T>) {
            if (!saved.IsSequence())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value.clear();
            for (const YAML::Node& entry : saved) {
                typename T::value_type item {};
                if (LoadItem(entry, item))
                    value.push_back(std::move(item));
            }
        } else if constexpr (IsArrayType<T> || IsPairType<T>) {
            LoadItem(saved, value);
        } else if constexpr (IsByteNumber<T>) {
            int number = 0;
            LoadValue(saved, number);
            if (!std::in_range<std::conditional_t<std::is_signed_v<T>, int8_t, uint8_t>>(number))
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value = (T)number;
        } else if constexpr (HasConverter<T>) {
            if (!YAML::convert<T>::decode(saved, value))
                throw YAML::TypedBadConversion<T>(saved.Mark());
        } else if constexpr (IsNamedEnum<T>) {
            LoadEnum(saved, value);
        } else if constexpr (HasFields<T>) {
            if (!saved.IsMap())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            if (s_ReportsUnknownFields)
                ReportUnknownFields(saved, GetCompilerTypeName<T>(), GetSavedNames<T>(), s_RenamedFields<T>);

            VisitSavedFields(value, [&](std::string_view name, auto& field) {
                const YAML::Node data = FindSavedField<T>(saved, std::string(name));
                if (!data)
                    return;

                LoadedFieldScope scope(GetCompilerTypeName<T>(), name);
                try {
                    if (s_SkipsBrokenFields)
                        LoadOrKeepValue(data, field);
                    else
                        LoadValue(data, field);
                } catch (const YAML::Exception& error) {
                    if (!s_SkipsBrokenFields)
                        throw YAML::Exception(error.mark, std::string(name) + ": " + error.msg);

                    ReportBrokenValue(error);
                }
            });
        } else {
            static_assert(AlwaysFalse<T>, "This type can't be loaded. Name its fields with Fields( ... ), leave it out with Unsaved( ... ), or give it Save and Load");
        }
    }
}
