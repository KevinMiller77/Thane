#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>

#include <entt/entt.hpp>

#include <Storage/Storage.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class PersistentComponent {
    public:
        PersistentComponent() = default;
        explicit PersistentComponent(const std::string& name, Thane::Reach reach = Thane::Reach::ThisScene, Thane::Lifetime lifetime = Thane::Lifetime::Playthrough)
            : Name(name), Reach(reach), Lifetime(lifetime) {}

        template<typename... T>
        PersistentComponent& Keep() {
            Choose(Choice::Keep, { { entt::type_info<T>::id(), std::string(entt::type_info<T>::name()) }... });
            return *this;
        }

        template<typename... T>
        PersistentComponent& Forget() {
            Choose(Choice::Forget, { { entt::type_info<T>::id(), std::string(entt::type_info<T>::name()) }... });
            return *this;
        }

        bool Keeps(const std::string& component) const;
        bool ForgetsUnregistered(entt::id_type component) const { return m_ForgottenUnregistered.count(component) > 0; }
        bool KeepsUnlisted() const { return m_Choice != Choice::Keep; }

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data, const std::string& entity);

        StorageHome GetHome() const { return { Reach, Lifetime }; }

        std::string Name;
        Thane::Reach Reach = Thane::Reach::ThisScene;
        Thane::Lifetime Lifetime = Thane::Lifetime::Playthrough;

    private:
        enum class Choice { Everything, Keep, Forget };

        struct ChosenType {
            entt::id_type ID;
            std::string TypeName;
        };

        void Choose(Choice choice, const std::vector<ChosenType>& types);
        bool CanChoose(Choice choice) const { return m_Choice == Choice::Everything || m_Choice == choice; }

        void AddProblem(const std::string& problem);
        void LogProblemsAs(const std::string& entity);
        static void WarnAboutOldValues(const YAML::Node& saved, const std::string& entity);

        Choice m_Choice = Choice::Everything;
        std::set<std::string> m_Chosen;
        std::set<entt::id_type> m_ForgottenUnregistered;

        std::optional<std::string> m_BuiltIn;

        std::string m_EntityName;
        std::vector<std::string> m_Problems;

        friend class RememberedEntities;
    };
}
