#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Asset/AssetRef.h>
#include <Asset/FontAsset.h>
#include <Events/InputCodes.h>
#include <Graphics/Font.h>
#include <Graphics/TextLayout.h>
#include <Text/Text.h>

#include "Widget.h"

namespace Thane {
    class Label : public Widget {
    public:
        Live<Thane::Text> Text;

        AssetRef<FontAsset> Font;
        std::optional<float> Size;
        Live<std::optional<Vec4f>> Color;
        TextAlign Align = TextAlign::Left;

        bool RichText = false;
        float PromptSize = 1.0f;

        bool Wraps = true;
        uint32_t MaxLines = 0;
        TextOverflow Overflow = TextOverflow::Grow;
        float MinSize = 0.0f;

        Label(const Live<Thane::Text>& text = {}) : Text(text) {}

        Fields( Text, Font, Size, Color, Align, RichText, PromptSize, Wraps, MaxLines, Overflow, MinSize );

    protected:
        Vec2f GetContentSize(const Vec2f& room) const override;
        void PlaceChildren(const AABB2D& box) override;
        void OnDraw(const AABB2D& box) override;
        std::string_view GetEngineTypeName() const override { return GetWidgetTypeName<Label>(); }

        const TextLayout& GetLayout() const { return FindLayout(m_Room); }
        virtual TextLayout MakeLayout(const std::string& words, const Thane::Font& font, const TextParams& params) const;

    private:
        bool LetsTextLookAroundWin() const override { return true; }

        struct KeptLayout {
            TextParams Params;
            TextLayout Layout;
            uint64_t AskedIn = 0;
        };

        struct Prompt {
            std::optional<std::vector<InputCode>> Inputs;
            std::vector<std::optional<Vec2i>> PictureSizes;

            bool operator==(const Prompt& other) const = default;
        };

        const TextLayout& FindLayout(const Vec2f& room) const;
        float FindHeightLimit(float room) const;
        TextParams GetParams(const Vec2f& room) const;
        Ref<Thane::Font> FindFont() const;
        std::vector<Prompt> FindPrompts() const;
        void UpdateWords() const;
        void ForgetOldLayouts() const;

        Vec2f m_Room;

        mutable uint64_t m_CheckedIn = 0;
        mutable std::vector<KeptLayout> m_Kept;
        mutable std::optional<Thane::Text> m_KeptText;
        mutable bool m_IsKeptRich = false;
        mutable std::string m_KeptLanguage;
        mutable std::string m_Words;
        mutable std::vector<std::string> m_PromptNames;
        mutable std::vector<Prompt> m_Prompts;
        mutable GamepadKind m_GamepadKind = GamepadKind::Xbox;
        mutable Ref<Thane::Font> m_Font;
        mutable uint64_t m_FallbackRevision = 0;
    };
}
