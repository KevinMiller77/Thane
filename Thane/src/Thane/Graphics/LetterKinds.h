#pragma once

namespace Thane {
    bool IsSpace(char32_t letter);
    bool IsNeverDrawn(char32_t letter);
    bool IsCombiningMark(char32_t letter);
    bool IsChineseJapaneseOrKorean(char32_t letter);

    bool CanLineEndBetween(char32_t left, char32_t right);
}
