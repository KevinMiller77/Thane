#pragma once

#include <Asset/AssetManager.h>
#include <Core/Ref.h>
#include <Core/ThaneInternal.h>
#include <Utils/GUID.h>

namespace Thane {
    template<typename T>
    class AssetRef {
    public:
        AssetRef() = default;
        AssetRef(const Ref<T>& asset) : m_Asset(asset) {}
        explicit AssetRef(const GUID& id) : m_SavedID(id), m_Asset(AssetManager::Load<T>(id)) {}

        const GUID& GetID() const { return m_SavedID.IsValid() || !m_Asset ? m_SavedID : m_Asset->GetID(); }
        const Ref<T>& Get() const { return m_Asset; }

    THANE_INTERNAL:
        static AssetRef WithoutLoading(const GUID& id) {
            AssetRef ref;
            ref.m_SavedID = id;
            return ref;
        }

    private:
        GUID m_SavedID;
        Ref<T> m_Asset;
    };
}
