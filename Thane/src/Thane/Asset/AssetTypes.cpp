#include "AssetTypes.h"

#include <unordered_map>

#include <Asset/AssetManager.h>

namespace Thane {
    static std::unordered_map<std::string, std::function<Ref<Asset>()>>& Types() {
        static std::unordered_map<std::string, std::function<Ref<Asset>()>> types;
        return types;
    }

    void AssetTypes::Register(const std::string& typeName, const std::function<Ref<Asset>()>& create) {
        bool isNew = Types().insert_or_assign(typeName, create).second;
        if (isNew)
            AssetManager::ImportChangedSources(typeName);
    }

    Ref<Asset> AssetTypes::Create(const std::string& typeName) {
        auto type = Types().find(typeName);
        return type != Types().end() ? type->second() : nullptr;
    }
}
