#include "TextLayout.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <optional>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

#include <Graphics/LetterKinds.h>
#include <Prompts/InputPrompts.h>
#include <Utils/Logging.h>
#include <Utils/UTF8.h>

namespace Thane {

    namespace TextTags {
        constexpr char Bold[]     = "b";
        constexpr char BoldEnd[]  = "/b";
        constexpr char Color[]    = "color=";
        constexpr char ColorEnd[] = "/color";
        constexpr char Wait[]     = "wait=";
        constexpr char Speed[]    = "speed=";
        constexpr char SpeedEnd[] = "/speed";
    }

    namespace {
        struct TextChar
        {
            char32_t Letter;
            Vec4f Color;
            bool Bold;

            std::optional<InputCode> Prompt = std::nullopt;
            uint32_t PromptNumber = 0;
            float WidthPerHeight = 1.0f;

            float Speed = 1.0f;
            float Wait = 0.0f;

            const Thane::Glyph* Glyph = nullptr;
        };

        struct TextLine
        {
            size_t Begin;
            size_t End;
            float Width;

            size_t NextBegin = 0;
        };
    }

    static float Advance(const Glyph* previous, const TextChar& next, const TextParams& params)
    {
        if (next.Prompt)
            return next.WidthPerHeight * params.PromptSize * params.Size;

        if (!next.Glyph)
            return 0.0f;

        float kerning = previous ? Font::GetKerning(*previous, *next.Glyph) : 0.0f;
        return (kerning + next.Glyph->Advance) * params.Size;
    }

    static TextChar MakeDot(const Font& font, const TextParams& params)
    {
        TextChar dot = { '.', params.Color, false };
        dot.Glyph = font.GetGlyphOrBox(dot.Letter);

        return dot;
    }

    static constexpr float s_RoundingTolerance = 0.0001f;
    static constexpr int s_SizeSearchSteps = 16;
    static constexpr int s_DotCount = 3;
    static constexpr char32_t s_BrokenByte = UTF8::LastLetter + 1;

    static bool IsPlainSpace(const TextChar& letter)
    {
        return IsSpace(letter.Letter) && letter.PromptNumber == 0;
    }

    // A text that is asked again with exactly the size it got must fit, also when that size was rounded on the way.
    static bool IsAboveLimit(float size, float limit)
    {
        return limit > 0.0f && size > limit * (1.0f + s_RoundingTolerance);
    }

    static bool AreInOnePrompt(const TextChar& left, const TextChar& right)
    {
        return left.PromptNumber > 0 && left.PromptNumber == right.PromptNumber;
    }

    // Chinese, Japanese and Korean marks stay with their letter, also in a box that is too narrow for both
    static bool CanWordBreakBetween(char32_t left, char32_t right)
    {
        return !IsCombiningMark(right) && !IsChineseJapaneseOrKorean(left) && !IsChineseJapaneseOrKorean(right);
    }

    // Spaces at the end of a line belong to no line, or they would make it wider and push a centered one aside.
    // A word wider than a whole line is broken inside only with Grow, also the name of an input without a picture. The others shorten or shrink it.
    // Where there is no room at all it stays whole, or each letter would be a line.
    static std::vector<TextLine> BreakLines(const std::vector<TextChar>& chars, const TextParams& params)
    {
        struct Break { TextLine LineBefore; size_t Next; };
        const bool canBreakWords = params.Overflow == TextOverflow::Grow && params.MaxWidth > TextParams::NoRoom;

        std::vector<TextLine> lines;
        TextLine line = { 0, 0, 0.0f };
        std::optional<Break> lastBreak;
        std::optional<Break> lastBreakInWord;

        float x = 0.0f;
        const Glyph* previous = nullptr;

        for (size_t i = 0; i < chars.size(); i++) {
            char32_t letter = chars[i].Letter;
            if (letter == '\n') {
                lines.push_back(line);
                line = { i + 1, i + 1, 0.0f };
                lastBreak.reset();
                lastBreakInWord.reset();
                x = 0.0f;
                previous = nullptr;
                continue;
            }

            const bool isInLine = i > line.Begin;
            if (isInLine && !AreInOnePrompt(chars[i - 1], chars[i]) && CanLineEndBetween(chars[i - 1].Letter, letter))
                lastBreak = { line, i };
            if (isInLine && canBreakWords && CanWordBreakBetween(chars[i - 1].Letter, letter))
                lastBreakInWord = { line, i };

            float advance = Advance(previous, chars[i], params);
            const std::optional<Break>& usedBreak = lastBreak ? lastBreak : lastBreakInWord;

            if (params.Wraps && IsAboveLimit(x + advance, params.MaxWidth) && usedBreak && !IsSpace(letter)) {
                lines.push_back(usedBreak->LineBefore);
                line = { usedBreak->Next, usedBreak->Next, 0.0f };
                i = usedBreak->Next - 1;
                lastBreak.reset();
                lastBreakInWord.reset();
                x = 0.0f;
                previous = nullptr;
                continue;
            }

            x += advance;
            previous = chars[i].Glyph;

            if (IsPlainSpace(chars[i])) {
                lastBreak = { line, i + 1 };
            } else {
                line.End = i + 1;
                line.Width = x;
            }
        }

        lines.push_back(line);
        for (size_t i = 0; i < lines.size(); i++)
            lines[i].NextBegin = i + 1 < lines.size() ? lines[i + 1].Begin : chars.size();

        return lines;
    }

    static size_t CountFittingLines(const std::vector<TextChar>& chars, const std::vector<TextLine>& lines, const Font& font, const TextParams& params)
    {
        float top = 0.0f;
        float bottom = 0.0f;

        for (size_t i = 0; i < lines.size(); i++) {
            bool hasPicture = std::any_of(chars.begin() + lines[i].Begin, chars.begin() + lines[i].End, [](const TextChar& letter) { return letter.Prompt.has_value(); });
            float sticksOut = hasPicture ? std::max(params.PromptSize - 1.0f, 0.0f) * 0.5f : 0.0f;

            float lineTop = -(float)i * font.GetLineHeight();
            top = std::max(top, lineTop + sticksOut);
            bottom = std::min(bottom, lineTop - 1.0f - sticksOut);

            bool isOneTooMany = params.MaxLines > 0 && i == params.MaxLines;
            if (isOneTooMany || IsAboveLimit((top - bottom) * params.Size, params.MaxHeight))
                return i;
        }

        return lines.size();
    }

    // Empty lines at the end that don't fit are left out, because nobody misses them. The first line is always shown.
    static std::vector<TextLine> BreakLinesWithoutBlankEnd(const std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        std::vector<TextLine> lines = BreakLines(chars, params);
        size_t shown = std::max<size_t>(CountFittingLines(chars, lines, font, params), 1);

        while (lines.size() > shown && lines.back().Begin == lines.back().End)
            lines.pop_back();

        return lines;
    }

    static bool FitsInLimits(const std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        std::vector<TextLine> lines = BreakLinesWithoutBlankEnd(chars, font, params);
        if (CountFittingLines(chars, lines, font, params) < lines.size())
            return false;

        return std::none_of(lines.begin(), lines.end(), [&](const TextLine& line) { return IsAboveLimit(line.Width, params.MaxWidth); });
    }

    // No size helps against more line breaks in the text than MaxLines. So only what can be shown is measured, with its dots.
    static std::vector<TextChar> CutAtMaxLines(const std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        size_t end = 0;
        for (uint32_t breaks = 0; end < chars.size(); end++) {
            if (chars[end].Letter == '\n' && ++breaks == params.MaxLines)
                break;
        }

        bool isRestBlank = std::all_of(chars.begin() + end, chars.end(), [](const TextChar& letter) { return letter.Letter == '\n' || IsPlainSpace(letter); });
        if (isRestBlank)
            return chars;

        while (end > 0 && IsPlainSpace(chars[end - 1]))
            end--;

        std::vector<TextChar> shown(chars.begin(), chars.begin() + end);
        shown.insert(shown.end(), s_DotCount, MakeDot(font, params));

        return shown;
    }

    // The largest size that fits, or MinSize if none does.
    static float FindFittingSize(const std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        std::vector<TextChar> shown = CutAtMaxLines(chars, font, params);
        if (FitsInLimits(shown, font, params))
            return params.Size;

        TextParams tried = params;
        tried.MaxWidth /= 1.0f + s_RoundingTolerance;
        tried.MaxHeight /= 1.0f + s_RoundingTolerance;

        float fitting = std::max(std::min(params.MinSize, params.Size), 0.0f);
        float tooLarge = params.Size;

        for (int i = 0; i < s_SizeSearchSteps; i++) {
            tried.Size = (fitting + tooLarge) * 0.5f;
            if (FitsInLimits(shown, font, tried))
                fitting = tried.Size;
            else
                tooLarge = tried.Size;
        }

        return fitting;
    }

    static float MeasureDots(int count, const TextChar& dot, const Glyph* previous, const TextParams& params)
    {
        return count > 0 ? Advance(previous, dot, params) + (count - 1) * Advance(dot.Glyph, dot, params) : 0.0f;
    }

    static bool CanCutBefore(const std::vector<TextChar>& chars, size_t index, const TextLine& line)
    {
        if (index == line.Begin)
            return true;

        const TextChar& last = chars[index - 1];
        bool isInsidePrompt = index < line.End && AreInOnePrompt(last, chars[index]);
        bool isBeforeMark = index < line.End && IsCombiningMark(chars[index].Letter);

        return !isInsidePrompt && !isBeforeMark && !IsPlainSpace(last);
    }

    // The shortened line is added behind all the others, so their places stay the same.
    static TextLine AddLineWithDots(std::vector<TextChar>& chars, const TextLine& line, const Font& font, const TextParams& params)
    {
        TextChar dot = MakeDot(font, params);

        size_t keptEnd = line.Begin;
        float keptWidth = 0.0f;
        const Glyph* lastKept = nullptr;

        float x = 0.0f;
        const Glyph* previous = nullptr;

        for (size_t i = line.Begin; i <= line.End; i++) {
            if (IsAboveLimit(x + MeasureDots(s_DotCount, dot, previous, params), params.MaxWidth))
                break;

            if (CanCutBefore(chars, i, line)) {
                keptEnd = i;
                keptWidth = x;
                lastKept = previous;
            }

            if (i < line.End) {
                x += Advance(previous, chars[i], params);
                previous = chars[i].Glyph;
            }
        }

        int dotCount = s_DotCount;
        while (dotCount > 0 && IsAboveLimit(keptWidth + MeasureDots(dotCount, dot, lastKept, params), params.MaxWidth))
            dotCount--;

        if (line.Begin < line.End) {
            const TextChar& styled = chars[std::max(keptEnd, line.Begin + 1) - 1];
            dot.Color = styled.Color;
            dot.Bold = styled.Bold;
            dot.Speed = styled.Speed;
        }

        std::vector<TextChar> shortened(chars.begin() + line.Begin, chars.begin() + keptEnd);
        shortened.insert(shortened.end(), dotCount, dot);

        size_t begin = chars.size();
        chars.insert(chars.end(), shortened.begin(), shortened.end());

        return { begin, chars.size(), keptWidth + MeasureDots(dotCount, dot, lastKept, params), chars.size() };
    }

    static std::vector<TextLine> BreakLinesWithDots(std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        std::vector<TextLine> lines = BreakLinesWithoutBlankEnd(chars, font, params);
        size_t shown = std::max<size_t>(CountFittingLines(chars, lines, font, params), 1);

        if (lines.size() > shown) {
            lines.resize(shown);

            TextLine& last = lines.back();
            while (last.End < chars.size() && chars[last.End].Letter != '\n')
                last.End++;

            last = AddLineWithDots(chars, last, font, params);
        }

        for (TextLine& line : lines) {
            if (IsAboveLimit(line.Width, params.MaxWidth))
                line = AddLineWithDots(chars, line, font, params);
        }

        return lines;
    }

    static bool ParseColor(const std::string& hex, Vec4f& color)
    {
        if ((hex.size() != 7 && hex.size() != 9) || hex[0] != '#')
            return false;

        char* end = nullptr;
        unsigned long value = std::strtoul(hex.c_str() + 1, &end, 16);
        if (*end != '\0')
            return false;

        if (hex.size() == 7)
            value = (value << 8) | 0xff;

        color = { ((value >> 24) & 0xff) / 255.0f, ((value >> 16) & 0xff) / 255.0f, ((value >> 8) & 0xff) / 255.0f, (value & 0xff) / 255.0f };
        return true;
    }

    // Adds the letter that starts at this byte, unless it is never drawn, and returns how many bytes it takes. A broken byte is a letter of its own.
    static size_t AddLetter(const std::string& text, size_t start, TextChar style, std::vector<TextChar>& chars)
    {
        std::optional<UTF8::Letter> letter = UTF8::ReadLetter(text, start);
        style.Letter = letter ? letter->Value : s_BrokenByte;
        if (style.Letter == '\n' || !IsNeverDrawn(style.Letter))
            chars.push_back(style);

        return letter ? letter->ByteCount : 1;
    }

    static void AddWords(const std::string& words, const TextChar& style, std::vector<TextChar>& chars)
    {
        for (size_t i = 0; i < words.size();)
            i += AddLetter(words, i, style, chars);
    }

    static std::vector<std::string> FindBrokenWords(const std::string& text)
    {
        auto isInWord = [&](size_t index) { return (uint8_t)text[index] >= 0x80 || std::isalpha((uint8_t)text[index]); };

        std::vector<std::string> words;
        for (size_t i = 0; i < text.size();) {
            if (std::optional<UTF8::Letter> letter = UTF8::ReadLetter(text, i)) {
                i += letter->ByteCount;
                continue;
            }

            size_t begin = i;
            while (begin > 0 && isInWord(begin - 1))
                begin--;
            while (i < text.size() && isInWord(i))
                i++;

            words.push_back(text.substr(begin, i - begin));
        }

        return words;
    }

    // Once for each broken word. What else is in the text may change all the time, such as a number that counts.
    static void ReportBrokenBytes(const std::string& text, const std::vector<TextChar>& chars)
    {
        bool hasBrokenByte = std::any_of(chars.begin(), chars.end(), [](const TextChar& letter) { return letter.Letter == s_BrokenByte; });
        if (!hasBrokenByte)
            return;

        static std::set<std::string> s_Reported;
        bool isNew = false;
        for (const std::string& word : FindBrokenWords(text))
            isNew |= s_Reported.insert(word).second;

        if (isNew)
            LOG_ERR("[Text] Not UTF-8, so each broken byte is a box: \"%s\"\n", UTF8::SpellOutBrokenBytes(text).c_str());
    }

    // Adds the pictures of an input or action, or their names where there is no picture. False if there is nothing with that name.
    static bool AddPrompt(const std::string& name, TextChar style, uint32_t number, std::vector<TextChar>& chars)
    {
        std::optional<std::vector<InputCode>> inputs = InputPrompts::FindInputs(name);
        if (!inputs)
            return false;

        style.PromptNumber = number;
        if (inputs->empty())
            AddWords(name, style, chars);

        for (size_t i = 0; i < inputs->size(); i++) {
            const InputCode& input = (*inputs)[i];
            if (i > 0)
                AddWords(" ", style, chars);

            if (std::optional<Vec2i> picture = InputPrompts::GetPictureSize(input))
                chars.push_back({ '\0', style.Color, style.Bold, input, number, (float)picture->X / picture->Y });
            else
                AddWords(InputPrompts::GetText(input), style, chars);
        }

        return true;
    }

    // The point is a dot on every computer, whatever its language
    static std::optional<float> ParseTagNumber(const std::string& tag, const char* name)
    {
        if (tag.rfind(name, 0) != 0)
            return std::nullopt;

        std::istringstream words(tag.substr(std::strlen(name)));
        words.imbue(std::locale::classic());

        float number = 0.0f;
        const bool isNumber = (words >> number) && words.peek() == std::istringstream::traits_type::eof();
        return isNumber && std::isfinite(number) ? std::optional(number) : std::nullopt;
    }

    // How the letters come when they are typed out one by one
    static void AddTyping(std::vector<TextChar>& chars, size_t first, float speed, float& wait)
    {
        for (size_t i = first; i < chars.size(); i++) {
            chars[i].Speed = speed;
            chars[i].Wait = std::exchange(wait, 0.0f);
        }
    }

    static std::vector<TextChar> ParseRichText(const std::string& text, const TextParams& params, float& waitAtEnd)
    {
        std::vector<TextChar> chars;
        std::vector<Vec4f> colors = { params.Color };
        std::vector<float> speeds = { 1.0f };
        int bold = 0;
        uint32_t promptCount = 0;
        size_t typedCount = 0;

        for (size_t i = 0; i < text.size(); i++) {
            AddTyping(chars, typedCount, speeds.back(), waitAtEnd);
            typedCount = chars.size();

            bool isSpecial = text[i] == '[' || text[i] == '{';
            if (isSpecial && i + 1 < text.size() && text[i + 1] == text[i]) {
                AddLetter(text, i, { '\0', colors.back(), bold > 0 }, chars);
                i++;
                continue;
            }

            if (text[i] == '{') {
                size_t close = text.find_first_of("{}", i + 1);
                bool isName = close != std::string::npos && text[close] == '}';
                if (isName && AddPrompt(text.substr(i + 1, close - i - 1), { '\0', colors.back(), bold > 0 }, promptCount + 1, chars)) {
                    promptCount++;
                    i = close;
                    continue;
                }
            }

            if (text[i] == '[') {
                size_t close = text.find(']', i);
                if (close != std::string::npos) {
                    std::string tag = text.substr(i + 1, close - i - 1);
                    Vec4f color;

                    const std::optional<float> wait = ParseTagNumber(tag, TextTags::Wait);
                    const std::optional<float> speed = ParseTagNumber(tag, TextTags::Speed);

                    bool known = true;
                    if (tag == TextTags::Bold)
                        bold++;
                    else if (tag == TextTags::BoldEnd)
                        bold = bold > 0 ? bold - 1 : 0;
                    else if (tag == TextTags::ColorEnd && colors.size() > 1)
                        colors.pop_back();
                    else if (tag.rfind(TextTags::Color, 0) == 0 && ParseColor(tag.substr(std::strlen(TextTags::Color)), color))
                        colors.push_back(color);
                    else if (wait && *wait >= 0.0f)
                        waitAtEnd += *wait;
                    else if (speed && *speed > 0.0f)
                        speeds.push_back(*speed);
                    else if (tag == TextTags::SpeedEnd && speeds.size() > 1)
                        speeds.pop_back();
                    else
                        known = false;

                    if (known) {
                        i = close;
                        continue;
                    }
                }
            }

            i += AddLetter(text, i, { '\0', colors.back(), bold > 0 }, chars) - 1;
        }

        AddTyping(chars, typedCount, speeds.back(), waitAtEnd);
        return chars;
    }

    static float FindLineStart(float width, const TextParams& params)
    {
        switch (params.Align) {
            case TextAlign::Left:   return 0.0f;
            case TextAlign::Center: return (params.MaxWidth > 0.0f ? params.MaxWidth * 0.5f : 0.0f) - width * 0.5f;
            case TextAlign::Right:  return (params.MaxWidth > 0.0f ? params.MaxWidth : 0.0f) - width;
        }

        return 0.0f;
    }

    // A line break takes no time, and an accent comes with its letter
    static void AddTypedLetter(const TextChar& letter, TextLayout& layout)
    {
        layout.WaitAtEnd += letter.Wait;
        const bool isPart = letter.Letter == '\n' || (IsCombiningMark(letter.Letter) && !layout.Letters.empty());
        if (!isPart)
            layout.Letters.push_back({ letter.Prompt ? PictureLetter : letter.Letter, letter.Speed, std::exchange(layout.WaitAtEnd, 0.0f) });
    }

    // A letter can come from a fallback font that is replaced while the layout is still drawn
    static void KeepFont(const Font& font, TextLayout& layout)
    {
        const bool isKept = std::any_of(layout.Fonts.begin(), layout.Fonts.end(), [&](const Ref<const Font>& kept) { return kept.get() == &font; });
        if (isKept)
            return;

        if (Ref<const Font> shared = font.weak_from_this().lock())
            layout.Fonts.push_back(shared);
    }

    // Which corner is the lower one depends on the size of the text, which can be negative
    static AABB2D GetBoxBetween(const Vec2f& corner, const Vec2f& opposite)
    {
        return AABB2D { corner, corner }.GetUnion({ opposite, opposite });
    }

    TextLayout LayoutText(const std::string& text, const Font& font, const TextParams& wanted)
    {
        TextParams params = wanted;

        TextLayout layout;
        float waitAtEnd = 0.0f;

        std::vector<TextChar> chars;
        if (params.RichText) {
            chars = ParseRichText(text, params, waitAtEnd);
        } else {
            chars.reserve(text.size());
            AddWords(text, { '\0', params.Color, false }, chars);
        }

        ReportBrokenBytes(text, chars);

        for (TextChar& letter : chars)
            letter.Glyph = letter.Prompt || letter.Letter == '\n' ? nullptr : font.GetGlyphOrBox(letter.Letter);

        if (params.Overflow == TextOverflow::Shrink)
            params.Size = FindFittingSize(chars, font, params);

        const size_t end = chars.size();
        std::vector<TextLine> lines = params.Overflow == TextOverflow::Grow ? BreakLines(chars, params) : BreakLinesWithDots(chars, font, params);
        const bool endsWithDots = !lines.empty() && lines.back().End > end;

        layout.LetterSize = params.Size;

        for (size_t line = 0; line < lines.size(); line++) {
            const TextLine& current = lines[line];

            float x = FindLineStart(current.Width, params);
            float y = -(float)line * font.GetLineHeight() * params.Size;
            const Glyph* previous = nullptr;

            float top = y + font.GetAscent() * params.Size;
            AABB2D box = GetBoxBetween({ x, top - params.Size }, { x + current.Width, top });
            layout.Bounds = line == 0 ? box : layout.Bounds.GetUnion(box);

            for (size_t i = current.Begin; i < current.End; i++) {
                AddTypedLetter(chars[i], layout);
                const size_t letter = layout.Letters.empty() ? 0 : layout.Letters.size() - 1;

                if (chars[i].Prompt) {
                    float height = params.PromptSize * params.Size;
                    Vec2f size = { chars[i].WidthPerHeight * height, height };
                    float middleOfLine = y + (font.GetAscent() - 0.5f) * params.Size;
                    layout.Prompts.push_back({ *chars[i].Prompt, { x + size.X * 0.5f, middleOfLine }, size, chars[i].Color, letter });
                    layout.Bounds = layout.Bounds.GetUnion(GetBoxBetween(layout.Prompts.back().Center - size * 0.5f, layout.Prompts.back().Center + size * 0.5f));

                    x += size.X;
                    previous = nullptr;
                    continue;
                }

                const Glyph* glyph = chars[i].Glyph;
                if (glyph) {
                    if (previous)
                        x += Font::GetKerning(*previous, *glyph) * params.Size;

                    layout.Glyphs.push_back({ glyph, { x, y }, chars[i].Color, chars[i].Bold, letter });
                    KeepFont(*glyph->Owner, layout);
                    x += glyph->Advance * params.Size;
                }

                previous = glyph;
            }

            for (size_t i = current.End; i < current.NextBegin; i++)
                AddTypedLetter(chars[i], layout);
        }

        layout.WaitAtEnd = endsWithDots ? 0.0f : layout.WaitAtEnd + waitAtEnd;

        return layout;
    }

}
