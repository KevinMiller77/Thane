#include "UnsavedLinks.h"

#include <algorithm>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetManager.h>
#include <Utils/Logging.h>

namespace Thane {
    static UnsavedLinks* s_Current = nullptr;

    static bool ReplaceWithEmpty(YAML::Node data, const std::string& id) {
        if (data.IsScalar() && data.Scalar() == id) {
            data = YAML::Node(YAML::NodeType::Null);
            return true;
        }

        bool isReplaced = false;
        for (auto item : data)
            isReplaced |= ReplaceWithEmpty(data.IsMap() ? item.second : item, id);

        return isReplaced;
    }

    UnsavedLinks::UnsavedLinks() : m_Outer(s_Current) {
        s_Current = this;
    }

    UnsavedLinks::~UnsavedLinks() {
        s_Current = m_Outer;
    }

    void UnsavedLinks::AddIfUnsaved(const Ref<Asset>& asset) {
        if (!s_Current || AssetManager::HasFile(*asset))
            return;

        std::vector<Ref<Asset>>& assets = s_Current->m_Assets;
        if (std::find(assets.begin(), assets.end(), asset) == assets.end())
            assets.push_back(asset);
    }

    Ref<Asset> UnsavedLinks::Find(const GUID& id) {
        if (!s_Current)
            return nullptr;

        const std::vector<Ref<Asset>>& assets = s_Current->m_Assets;
        auto found = std::find_if(assets.begin(), assets.end(), [&](const Ref<Asset>& asset) { return asset->GetID() == id; });

        return found != assets.end() ? *found : nullptr;
    }

    bool UnsavedLinks::Contains(const YAML::Node& link) const {
        return link.IsScalar() && std::any_of(m_Assets.begin(), m_Assets.end(), [&](const Ref<Asset>& asset) { return asset->GetID().ToString() == link.Scalar(); });
    }

    void UnsavedLinks::RemoveFrom(YAML::Node data, const std::string& owner) const {
        static std::set<std::string> s_Reported;

        for (const Ref<Asset>& asset : m_Assets) {
            if (ReplaceWithEmpty(data, asset->GetID().ToString()) && s_Reported.insert(owner + asset->GetTypeName()).second)
                LOG_ERR("[Asset] %s uses a %s without a file, so the link isn't saved. Save the %s with AssetManager::Save, or set it again after loading\n", owner.c_str(), asset->GetTypeName(), asset->GetTypeName());
        }
    }
}
