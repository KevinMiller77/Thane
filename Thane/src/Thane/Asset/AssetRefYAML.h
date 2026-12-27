#pragma once

#include <memory>
#include <string>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRef.h>
#include <Asset/UnsavedLinks.h>
#include <Storage/SkipBrokenFields.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace LogStr {
        inline constexpr char NoIDOfA[] = " is no ID of a ";
    }
}

namespace YAML {
    template<typename T>
    struct convert<Thane::AssetRef<T>> {
        static Node encode(const Thane::AssetRef<T>& link) {
            bool isLoaded = link.Get() && link.Get()->GetID() == link.GetID();
            if (isLoaded)
                Thane::UnsavedLinks::AddIfUnsaved(link.Get());

            return link.GetID().IsValid() ? Node(link.GetID().ToString()) : Node();
        }

        static bool decode(const Node& node, Thane::AssetRef<T>& link) {
            const bool isRefused = Thane::s_SkipsBrokenFields && node.IsScalar() && !Thane::GUID::FromString(node.as<std::string>()).IsValid();
            if (isRefused)
                throw RepresentationException(node.Mark(), node.as<std::string>() + Thane::LogStr::NoIDOfA + T::TypeName);

            link = {};
            if (node.IsNull())
                return true;
            if (!node.IsScalar())
                return false;

            Thane::GUID id = Thane::GUID::FromString(node.as<std::string>());
            if (Ref<T> unsaved = std::dynamic_pointer_cast<T>(Thane::UnsavedLinks::Find(id)))
                link = unsaved;
            else if (id.IsValid())
                link = Thane::AssetRef<T>(id);
            else
                LOG_ERR("[Asset] A link to a %s has the broken ID %s\n", T::TypeName, node.as<std::string>().c_str());

            return true;
        }
    };
}
