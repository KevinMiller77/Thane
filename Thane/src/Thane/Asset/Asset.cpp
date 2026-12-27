#include "Asset.h"

namespace Thane {
    void Asset::SetID(const GUID& id) {
        if (id == m_ID)
            return;

        m_ID = id;
        MarkDirty();
    }

    void Asset::SetCodeName(const std::string& name) {
        if (name == m_CodeName)
            return;

        m_CodeName = name;
        MarkDirty();
    }

    void Asset::SetSourcePath(const std::string& path) {
        if (path == m_SourcePath)
            return;

        m_SourcePath = path;
        MarkDirty();
    }

    std::string Asset::GetCodeNameOrID() const {
        return m_CodeName.empty() ? m_ID.ToString() : m_CodeName;
    }
}
