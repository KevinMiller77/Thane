#include "UIStyle.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Core/EngineAssets.h>
#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Looks );
    LogStr( OnLine, " (line " );

    static constexpr char s_EngineStyle[] = "ui/Plain.thebble";

    // Never the same twice, also not in another style. So a widget sees that its style was swapped or changed
    uint64_t UIStyle::MakeRevision() {
        static uint64_t s_Last = 0;
        return ++s_Last;
    }

    static void ReportNameless(const std::string& style, const std::string& line = {}) {
        LOG_ERR("[UI] A look of %s has no name%s, so it isn't used. Name it after a widget, such as Button or Button.Danger\n", style.c_str(), line.c_str());
    }

    static Look CorrectChangeSeconds(Look look, const std::string& name, const std::string& style) {
        const bool canBeUsed = !look.ChangeSeconds || (std::isfinite(*look.ChangeSeconds) && *look.ChangeSeconds >= 0.0f);
        if (canBeUsed)
            return look;

        LOG_ERR("[UI] ChangeSeconds of the look %s of %s is %.2f, which is no time, so it changes at once\n", name.c_str(), style.c_str(), *look.ChangeSeconds);
        look.ChangeSeconds = 0.0f;

        return look;
    }

    void UIStyle::SetLook(const std::string& name, const Look& look) {
        if (name.empty()) {
            ReportNameless(GetCodeNameOrID());
            return;
        }

        m_Looks[name] = CorrectChangeSeconds(look, name, GetCodeNameOrID());
        m_Revision = MakeRevision();
        MarkDirty();
    }

    // What every widget falls back to, so a game without a style still shows something
    const Ref<UIStyle>& UIStyle::GetEngineStyle() {
        static const Ref<UIStyle> s_Style = [] {
            const Ref<UIStyle> loaded = AssetFile::Load<UIStyle>(std::filesystem::u8path(EngineAssets::Path(s_EngineStyle)));
            return loaded ? loaded : CreateRef<UIStyle>();
        }();

        return s_Style;
    }

    // Button.Danger, then Button
    std::vector<std::string> UIStyle::ListNames(const std::string& name) {
        std::vector<std::string> names;
        for (size_t end = name.size(); end != std::string::npos && end > 0; end = name.rfind('.', end - 1))
            names.push_back(name.substr(0, end));

        return names;
    }

    struct NamedPart {
        const LookPart* Part = nullptr;
        size_t Name = 0;
    };

    // The first color wins. One without a sprite of its own name is meant for a plain box, so it doesn't tint the sprite of a name before it
    static void TakeColor(Paint& combined, const std::vector<NamedPart>& parts, Paint LookPart::* paint) {
        const auto hasSprite = [&](const NamedPart& part) {
            const Ref<Sprite>& sprite = (part.Part->*paint).Sprite.Get();
            return sprite && !sprite->CouldNotBeLoaded();
        };

        combined.Color.reset();
        const auto shown = std::find_if(parts.begin(), parts.end(), hasSprite);
        for (auto part = parts.begin(); part != parts.end(); part++) {
            const bool isForSprite = std::any_of(part, parts.end(), [&](const NamedPart& weaker) { return weaker.Name == part->Name && hasSprite(weaker); });
            const bool canBeUsed = isForSprite || shown == parts.end() || part->Name < shown->Name;
            const std::optional<Vec4f>& color = (part->Part->*paint).Color;
            if (!color || !canBeUsed)
                continue;

            combined.Color = color;
            combined.IsColorWithoutSprite = !isForSprite;
            return;
        }
    }

    struct NamedLook {
        const Look* Found = nullptr;
        size_t Name = 0;
    };

    static std::vector<NamedLook> FindLooks(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names) {
        std::vector<NamedLook> looks;
        for (size_t i = 0; i < names.size(); i++) {
            for (const Ref<UIStyle>& style : styles) {
                if (const auto found = style->GetLooks().find(names[i]); found != style->GetLooks().end())
                    looks.push_back({ &found->second, i });
            }
        }

        return looks;
    }

    // The state counts first, then the name, then the style. So Button.Focused comes before Button.Danger, and a red button still shows that it has the focus
    static LookPart Combine(const std::vector<NamedLook>& looks, const std::vector<LookPart Look::*>& states) {
        std::vector<NamedPart> parts;
        for (LookPart Look::* state : states) {
            for (const NamedLook& look : looks)
                parts.push_back({ &(look.Found->*state), look.Name });
        }

        for (const NamedLook& look : looks)
            parts.push_back({ look.Found, look.Name });

        LookPart combined;
        for (const NamedPart& part : parts)
            combined.TakeMissingFrom(*part.Part);

        TakeColor(combined.Back, parts, &LookPart::Back);
        TakeColor(combined.Fill, parts, &LookPart::Fill);

        return combined;
    }

    LookPart UIStyle::CombineLooks(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names, const std::vector<LookPart Look::*>& states) {
        return Combine(FindLooks(styles, names), states);
    }

    // The engine's own style comes after all others. But a game that only has a look for Button.Danger gets the engine's Button as if it were its own, so its red button shows the focus too
    LookPart UIStyle::CombineWithEngineStyle(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names, const std::vector<LookPart Look::*>& states) {
        const std::vector<NamedLook> ofEngine = FindLooks({ GetEngineStyle() }, names);
        std::vector<NamedLook> looks = FindLooks(styles, names);
        const size_t firstMissing = looks.empty() ? 0 : looks.back().Name + 1;
        for (const NamedLook& look : ofEngine) {
            if (look.Name >= firstMissing)
                looks.push_back(look);
        }

        LookPart combined = Combine(looks, states);
        combined.TakeMissingFrom(Combine(ofEngine, states));

        return combined;
    }

    void LookTiming::TakeMissingFrom(const LookTiming& weaker) {
        if (!Seconds)
            Seconds = weaker.Seconds;
        if (!Ease)
            Ease = weaker.Ease;
    }

    // Each for itself, so Button.Danger can have another ease in the time of Button
    LookTiming UIStyle::FindTiming(const std::vector<Ref<UIStyle>>& styles, const std::vector<std::string>& names) {
        LookTiming timing;
        for (const std::string& name : names) {
            for (const Ref<UIStyle>& style : styles) {
                if (auto found = style->m_Looks.find(name); found != style->m_Looks.end())
                    timing.TakeMissingFrom({ found->second.ChangeSeconds, found->second.Ease });
            }
        }

        return timing;
    }

    static YAML::Node LeaveOutUnset(const YAML::Node& saved) {
        if (!saved.IsMap())
            return saved;

        YAML::Node set(YAML::NodeType::Map);
        for (const auto& field : saved) {
            const YAML::Node value = LeaveOutUnset(field.second);
            const bool isUnset = value.IsNull() || (value.IsMap() && value.size() == 0);
            if (!isUnset)
                set[field.first] = value;
        }

        return set;
    }

    void UIStyle::Serialize(YAML::Node& data) const {
        YAML::Node looks(YAML::NodeType::Map);
        for (const auto& [name, look] : m_Looks)
            looks[name] = LeaveOutUnset(SaveValue(look));

        data[Str::Looks] = looks;
    }

    bool UIStyle::Deserialize(const YAML::Node& data, uint32_t version) {
        const std::string file = GetFilePath().empty() ? std::string(TypeName) : GetFilePath().stem().u8string();

        ReportUnknownFieldsScope scope;
        ReportUnknownFields(data, file, { Str::Looks }, {});
        const YAML::Node looks = data[Str::Looks];
        if (looks && !looks.IsNull() && !looks.IsMap())
            return false;

        m_Looks.clear();
        m_Revision = MakeRevision();

        for (const auto& saved : looks)
            LoadLook(saved.first, saved.second, file);

        return true;
    }

    // One that can't be read loses only itself. A name with nothing after it is a look that sets nothing
    void UIStyle::LoadLook(const YAML::Node& savedName, const YAML::Node& saved, const std::string& file) {
        const std::string name = savedName.IsScalar() ? savedName.Scalar() : std::string();
        auto writeLine = [](const YAML::Mark& mark) { return LogStr::OnLine + std::to_string(mark.line + 1) + ")"; };
        if (name.empty()) {
            ReportNameless(file, writeLine(savedName.Mark()));
            return;
        }

        if (m_Looks.contains(name)) {
            LOG_ERR("[UI] %s has two looks with the name %s, so the second one%s isn't used\n", file.c_str(), name.c_str(), writeLine(savedName.Mark()).c_str());
            return;
        }

        LoadedFieldScope place(file, name);
        try {
            Look look;
            if (!saved.IsNull())
                LoadValue(LeaveOutUnset(saved), look);

            m_Looks[name] = CorrectChangeSeconds(look, name, file);
        } catch (const YAML::Exception& error) {
            const bool hasLine = error.mark.line > 0;
            LOG_ERR("[UI] The look %s of %s can't be read, so it isn't used. %s%s\n", name.c_str(), file.c_str(), error.msg.c_str(), writeLine(hasLine ? error.mark : savedName.Mark()).c_str());
        }
    }
}
