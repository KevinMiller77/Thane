#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

#include <Tables/Tables.h>

namespace Thane {
    template<typename T>
    class RowRef {
    public:
        RowRef() = default;
        RowRef(const char* id) : m_ID(id) {}
        RowRef(const std::string& id) : m_ID(id) {}

        const std::string& GetID() const { return m_ID; }
        bool IsEmpty() const { return m_ID.empty(); }

        const T& operator*() const { return Tables::Get<T>(m_ID); }
        const T* operator->() const { return &Tables::Get<T>(m_ID); }

        bool operator==(const RowRef& other) const = default;

        void Save(YAML::Node& data) const { data = m_ID; }
        void Load(const YAML::Node& data) { m_ID = Tables::LoadID<T>(data); }

    private:
        std::string m_ID;
    };
}
