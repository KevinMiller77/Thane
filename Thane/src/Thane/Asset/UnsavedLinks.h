#pragma once

#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    class UnsavedLinks {
    public:
        UnsavedLinks();
        ~UnsavedLinks();

        UnsavedLinks(const UnsavedLinks&) = delete;
        UnsavedLinks& operator=(const UnsavedLinks&) = delete;

        static void AddIfUnsaved(const Ref<Asset>& asset);
        static Ref<Asset> Find(const GUID& id);

        const std::vector<Ref<Asset>>& GetAssets() const { return m_Assets; }
        bool Contains(const YAML::Node& link) const;

        void RemoveFrom(YAML::Node data, const std::string& owner) const;

    private:
        std::vector<Ref<Asset>> m_Assets;
        UnsavedLinks* m_Outer = nullptr;
    };
}
