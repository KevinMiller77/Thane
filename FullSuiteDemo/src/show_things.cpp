#include <show_things.h>

#include <cmath>

#include <places.h>

using namespace Thane;

namespace Demo {
    void HearTouches::OnContactBegin(const Contact2D& contact) {
        m_Heard.push_back("blocks " + contact.Other.GetName());
    }

    void HearTouches::OnContactEnd(const Contact2D& contact) {
        m_Heard.push_back("lets go");
    }

    void HearTouches::OnOverlapBegin(const Contact2D& contact) {
        m_Heard.push_back((contact.AlreadyInside ? "already in " : "in ") + contact.Other.GetName());
    }

    void HearTouches::OnOverlapEnd(const Contact2D& contact) {
        m_Heard.push_back(contact.Other.IsValid() ? "out " + contact.Other.GetName() : "out, removed");
    }

    int HearNotifies::GetCount(const std::string& name) const {
        const auto found = m_Counts.find(name);
        return found != m_Counts.end() ? found->second : 0;
    }

    void HearNotifies::OnNotify(const std::string& name) {
        m_Counts[name]++;
    }

    void RegisterShowThings() {
        RegisterTypes<HearTouches, HearNotifies, WalkByAction, PrepareRoom, BounceOff, GiveGold, FillRoom>();
    }

    bool IsNear(float value, float wanted, float by) {
        return std::abs(value - wanted) <= by;
    }

    bool IsNear(const Vec2f& value, const Vec2f& wanted, float by) {
        return IsNear(value.X, wanted.X, by) && IsNear(value.Y, wanted.Y, by);
    }

    AnimInstance& GetAnimator(const std::string& name) {
        return *FindByName(name).GetComponent<SpriteAnimatorComponent>().Animator;
    }

    void SetWords(const std::string& name, const Text& words) {
        if (const Entity entity = FindByName(name))
            entity.GetComponent<TextComponent>().Text = words;
    }

    std::string GetWords(const std::string& name) {
        return FindByName(name).GetComponent<TextComponent>().Text.Get();
    }

    void SetVelocity(const std::string& name, const Vec2f& velocity) {
        if (const Entity mover = FindByName(name))
            mover.GetComponent<MoverComponent2D>().Velocity = velocity;
    }

    std::vector<std::string> GetHeard(const std::string& name) {
        const Entity thing = FindByName(name);
        return thing && thing.GetScript<HearTouches>() ? thing.GetScript<HearTouches>()->GetHeard() : std::vector<std::string>();
    }

    bool HasHeard(const std::string& name, const std::vector<std::string>& wanted) {
        const std::vector<std::string> heard = GetHeard(name);
        if (heard == wanted)
            return true;

        std::string all;
        for (const std::string& one : heard)
            all += (all.empty() ? "" : ", ") + one;
        LOG_ERR("[Demo] %s heard: %s\n", name.c_str(), all.c_str());

        return false;
    }

    // AssetManager::Save only writes while a game is developed
    bool MakesFiles() {
#ifdef THN_DEBUG
        return true;
#else
        return false;
#endif
    }

    // Files that the show makes while it runs. They are gone after each part
    static constexpr char MadeFolder[] = "ShowMade";

    std::string GetMadePath(const std::string& file) {
        return std::string(MadeFolder) + "/" + file;
    }

    std::filesystem::path GetMadeFile(const std::string& file) {
        return AssetManager::GetAssetFolder() / MadeFolder / file;
    }

    void RemoveMadeFiles() {
        std::error_code error;
        std::filesystem::remove_all(AssetManager::GetAssetFolder() / MadeFolder, error);
    }
}
