#pragma once

#include <functional>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Storage/FieldsYAML.h>
#include <Tables/DataTable.h>

namespace Thane {
    template<typename T>
    struct LoadedRows {
        std::vector<std::pair<std::string, T>> Rows;
        std::unordered_map<std::string, size_t> IndicesByID;

        T Defaults {};
    };

    template<typename T>
    class RowRef;

    class Tables {
    public:
        template<typename T>
        static const T& Get(const std::string& id) {
            const LoadedRows<T>& loaded = GetLoaded<T>();
            const auto found = loaded.IndicesByID.find(id);
            if (found != loaded.IndicesByID.end())
                return loaded.Rows[found->second].second;

            ReportUnknownID(GetRowTypeName<T>(), GetTypeName<T>(), id);
            return loaded.Defaults;
        }

        template<typename T>
        static bool Exists(const std::string& id) { return GetLoaded<T>().IndicesByID.contains(id); }

        template<typename T>
        static const std::vector<std::pair<std::string, T>>& GetAll() { return GetLoaded<T>().Rows; }

    THANE_INTERNAL:
        static bool HasRowsOf(const std::string& type);
        static bool HaveMistakes();
        static size_t CountRenames(const std::string& type, const std::string& id);

        static void ReadAgain();
        static void ForgetOldRows();
        static void Forget();

        template<typename T>
        static const std::string* FindCurrentID(const std::string& id) {
            const LoadedRows<T>& loaded = GetLoaded<T>();
            const auto found = loaded.IndicesByID.find(id);
            return found != loaded.IndicesByID.end() ? &loaded.Rows[found->second].first : nullptr;
        }

    private:
        struct FoundRow {
            std::string ID;
            std::string Path;
            YAML::Node Fields;
        };

        class MakingScope {
        public:
            explicit MakingScope(const std::string& type);
            ~MakingScope();

        private:
            std::string m_Type;
        };

        static Ref<void>& GetSlot(const std::type_index& type);
        static std::vector<FoundRow> FindRows(const std::string& type, const std::string& structName);
        static void AddOldIDs(const std::string& type, std::unordered_map<std::string, size_t>& indicesByID);
        static bool LoadRow(const FoundRow& row, const std::function<void()>& load);
        static void ReportUnknownID(const std::string& type, const std::string& structName, const std::string& id);

        static std::string ReadID(const YAML::Node& saved);
        static void ReportBrokenLink(const std::string& type, const std::string& structName, const YAML::Node& saved);

        template<typename T>
        static std::string LoadID(const YAML::Node& saved) {
            const std::string id = ReadID(saved);
            if (id.empty())
                return id;

            const LoadedRows<T>& loaded = GetLoaded<T>();
            const auto found = loaded.IndicesByID.find(id);
            if (found != loaded.IndicesByID.end())
                return loaded.Rows[found->second].first;

            ReportBrokenLink(GetRowTypeName<T>(), GetTypeName<T>(), saved);
            return id;
        }

        template<typename T>
        static const LoadedRows<T>& GetLoaded() {
            static_assert(IsRowType<T>, "A row is a struct with fields, or one with its own Save and Load");

            Ref<void>& slot = GetSlot(typeid(T));
            if (slot)
                return *std::static_pointer_cast<LoadedRows<T>>(slot);

            std::vector<FoundRow> found;
            const Ref<LoadedRows<T>> loaded = MakeWithDefaults<T>(found);
            slot = loaded;

            for (size_t i = 0; i < found.size(); i++) {
                T& row = loaded->Rows[i].second;
                if (!LoadRow(found[i], [&] { LoadValue(found[i].Fields, row); }))
                    row = T {};
            }

            return *loaded;
        }

        template<typename T>
        static Ref<LoadedRows<T>> MakeWithDefaults(std::vector<FoundRow>& found) {
            MakingScope scope(GetRowTypeName<T>());
            found = FindRows(GetRowTypeName<T>(), GetTypeName<T>());

            const Ref<LoadedRows<T>> made = CreateRef<LoadedRows<T>>();
            made->Rows.reserve(found.size());
            for (const FoundRow& row : found) {
                made->IndicesByID[row.ID] = made->Rows.size();
                made->Rows.emplace_back(row.ID, T {});
            }

            AddOldIDs(GetRowTypeName<T>(), made->IndicesByID);

            return made;
        }

        template<typename T>
        friend class RowRef;
    };
}
