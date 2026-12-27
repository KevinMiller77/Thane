#include "Label.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <Graphics/Renderer2D.h>
#include <Prompts/InputPrompts.h>
#include <Text/Languages.h>
#include <Text/TextTables.h>

#include "UISettings.h"

namespace Thane {
    static constexpr float s_RoomTolerance = 0.001f;
    static constexpr float s_NoRoom = 0.0001f;
    static constexpr char s_DoubledBrace[] = "{{";

    Vec2f Label::GetContentSize(const Vec2f& room) const {
        const Vec2f children = Widget::GetContentSize(room);
        const Vec2f text = FindLayout(room).Bounds.GetSize();

        return { std::max(children.X, text.X), std::max(children.Y, text.Y) };
    }

    // A new text begins here too, or one that the game sets after the update would be seen whole for a frame
    void Label::PlaceChildren(const AABB2D& box) {
        m_Room = box.GetSize();
        StartTyping();
        m_Typing.IsPlaced = true;
        Widget::PlaceChildren(box);
    }

    bool Label::IsNewText() const { return !m_Typing.Words || !Text.Get().HasOnlyOtherNumbers(*m_Typing.Words); }

    bool Label::IsTyping() const {
        const bool isOn = Typewriter.LettersPerSecond > 0.0f && Text.Get() != Thane::Text();
        return isOn && (IsNewText() || (!m_Typing.IsDone && m_Typing.Language == Languages::GetCurrent().Code));
    }

    void Label::ShowAll() {
        StartTyping();
        ShowRest();
    }

    void Label::ShowRest() {
        m_Typing.HasToTell |= !m_Typing.IsDone;
        m_Typing.IsDone = true;
    }

    // From the beginning for another text. The same one in another language was read already, so all of it is shown. A text that isn't typed is told too, for a player who wants all of it at once
    void Label::StartTyping() {
        const std::string& language = Languages::GetCurrent().Code;
        if (m_Typing.Words == Text.Get() && m_Typing.Language == language)
            return;

        if (IsNewText()) {
            const bool isEmpty = Text.Get() == Thane::Text();
            const bool isTyped = Typewriter.LettersPerSecond > 0.0f && !isEmpty;
            m_Typing = { .IsDone = !isTyped, .HasToTell = !isTyped && !isEmpty };
        } else if (m_Typing.Language != language) {
            ShowRest();
        }

        m_Typing.Words = Text.Get();
        m_Typing.Language = language;
    }

    // False if there is no other letter, or it isn't time for it yet
    bool Label::ShowNext(const TextLayout& layout) {
        const bool isAtEnd = m_Typing.Shown >= layout.Letters.size();
        const TypedLetter next = isAtEnd ? TypedLetter { .Wait = layout.WaitAtEnd } : layout.Letters[m_Typing.Shown];
        const float needed = next.Wait + (isAtEnd ? 0.0f : 1.0f / (next.Speed * Typewriter.LettersPerSecond));
        if (m_Typing.Seconds < needed)
            return false;

        m_Typing.Seconds -= needed;
        if (isAtEnd) {
            ShowRest();
            return false;
        }

        m_Typing.Shown++;
        OnLetter(next.Letter);

        return true;
    }

    // It begins once it was laid out, because only then it is known which letters are shown. What it tells may remove it or change its text
    void Label::UpdateInTime(float seconds) {
        StartTyping();
        if (!(Typewriter.LettersPerSecond > 0.0f))
            ShowRest();

        if (!m_Typing.IsDone && m_Typing.IsPlaced) {
            m_Typing.Seconds += seconds;
            while (m_Screen && !m_Typing.IsDone && !IsNewText() && ShowNext(GetLayout())) {}
        }

        if (m_Screen && m_Typing.HasToTell && !IsNewText()) {
            m_Typing.HasToTell = false;
            OnTyped();
        }
    }

    // Laid out in the exact room and only moved to whole pixels, or the words could break elsewhere than when they were measured
    void Label::OnDraw(const AABB2D& box) {
        const TextLayout& layout = GetLayout();
        Renderer2D::DrawString(layout, { box.Min.X, box.Max.Y - layout.Bounds.Max.Y, 0.0f }, -1, Vec3f(), m_Typing.IsDone ? AllLetters : m_Typing.Shown);
    }

    Ref<Thane::Font> Label::FindFont() const {
        for (const AssetRef<FontAsset>& font : { Font, GetLook().Font }) {
            if (font.Get() && !font.Get()->CouldNotBeLoaded())
                return font.Get()->GetFont();
        }

        return Thane::Font::GetDefault();
    }

    // No room at all is still a limit, while 0 means that there is none. What its parent has left is no limit
    float Label::FindHeightLimit(float room) const {
        if (HasRoomToFill(Y))
            return std::max(room, s_NoRoom);

        return std::isfinite(MaxHeight) ? std::max(MaxHeight - GetPadding().Y * 2.0f, s_NoRoom) : 0.0f;
    }

    TextParams Label::GetParams(const Vec2f& room) const {
        const float scale = UISettings::GetCurrent().TextScale;

        TextParams params;
        params.Align = Align;
        params.Size = Size.value_or(GetLook().TextSize.value_or(params.Size)) * scale;
        params.MaxWidth = std::isfinite(room.X) ? std::max(room.X, s_NoRoom) : 0.0f;
        params.MaxHeight = FindHeightLimit(room.Y);
        params.MaxLines = MaxLines;
        params.Wraps = Wraps;
        params.Overflow = Overflow;
        params.MinSize = MinSize * scale;
        params.Color = Color.Get().value_or(GetLook().TextColor.value_or(params.Color));
        params.RichText = RichText;
        params.PromptSize = PromptSize;

        return params;
    }

    TextLayout Label::MakeLayout(const std::string& words, const Thane::Font& font, const TextParams& params) const {
        return LayoutText(words, font, params);
    }

    // Two texts with one ID are equal in every language. A name that wasn't known has a doubled brace, and may be known by now
    void Label::UpdateWords() const {
        const std::string& language = Languages::GetCurrent().Code;
        const uint64_t tablesRevision = TextTables::GetRevision();
        const bool isSameText = m_KeptText == Text.Get() && m_IsKeptRich == RichText && m_KeptLanguage == language && m_TablesRevision == tablesRevision;
        const bool canHaveNewNames = RichText && m_Words.find(s_DoubledBrace) != std::string::npos;
        if (isSameText && !canHaveNewNames)
            return;

        std::string words = RichText ? Text.Get().GetRichText() : Text.Get().Get();
        if (isSameText && words == m_Words)
            return;

        m_KeptText = Text.Get();
        m_IsKeptRich = RichText;
        m_KeptLanguage = language;
        m_TablesRevision = tablesRevision;
        m_Words = std::move(words);
        m_Kept.clear();

        m_PromptNames.clear();
        if (RichText) {
            for (const NameInText& found : Thane::Text(m_Words).FindNamesWithoutValue())
                m_PromptNames.push_back(found.Name);
        }
    }

    std::vector<Label::Prompt> Label::FindPrompts() const {
        std::vector<Prompt> prompts;
        for (const std::string& name : m_PromptNames) {
            Prompt& prompt = prompts.emplace_back(Prompt { InputPrompts::FindInputs(name) });
            for (const InputCode& input : prompt.Inputs.value_or(std::vector<InputCode>()))
                prompt.PictureSizes.push_back(InputPrompts::GetPictureSize(input));
        }

        return prompts;
    }

    // Another gamepad or other keys change what stands for an action, while the words stay the same
    void Label::ForgetOldLayouts() const {
        UpdateWords();

        const Ref<Thane::Font> font = FindFont();
        const uint64_t fallbackRevision = Thane::Font::GetFallbackRevision();
        const GamepadKind gamepadKind = m_PromptNames.empty() ? m_GamepadKind : InputPrompts::GetGamepadKind();
        std::vector<Prompt> prompts = FindPrompts();
        if (font != m_Font || fallbackRevision != m_FallbackRevision || gamepadKind != m_GamepadKind || prompts != m_Prompts)
            m_Kept.clear();

        m_Font = font;
        m_FallbackRevision = fallbackRevision;
        m_GamepadKind = gamepadKind;
        m_Prompts = std::move(prompts);
    }

    static bool IsSameLimit(float left, float right) {
        return (left > 0.0f) == (right > 0.0f) && std::abs(left - right) <= s_RoomTolerance;
    }

    static bool IsSame(TextParams left, const TextParams& right) {
        if (!IsSameLimit(left.MaxWidth, right.MaxWidth) || !IsSameLimit(left.MaxHeight, right.MaxHeight))
            return false;

        left.MaxWidth = right.MaxWidth;
        left.MaxHeight = right.MaxHeight;
        return left == right;
    }

    // Each widget around it can ask with another room, and drawing asks once more. What nobody asked for in the last frame goes
    const TextLayout& Label::FindLayout(const Vec2f& room) const {
        if (m_CheckedIn != GetFrame()) {
            std::erase_if(m_Kept, [this](const KeptLayout& kept) { return kept.AskedIn != m_CheckedIn; });
            m_CheckedIn = GetFrame();
            ForgetOldLayouts();
        }

        const TextParams params = GetParams(room);
        auto kept = std::find_if(m_Kept.begin(), m_Kept.end(), [&](const KeptLayout& layout) { return IsSame(layout.Params, params); });
        if (kept == m_Kept.end())
            kept = m_Kept.insert(kept, { params, m_Font ? MakeLayout(m_Words, *m_Font, params) : TextLayout() });

        kept->AskedIn = m_CheckedIn;
        return kept->Layout;
    }
}
