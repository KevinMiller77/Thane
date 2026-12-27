#pragma once

namespace Thane {
    enum class SizeKind { Content, Pixels, Fill };

    struct Size {
        SizeKind Kind = SizeKind::Content;
        float Amount = 0.0f;

        Size(float uiPixels) : Kind(SizeKind::Pixels), Amount(uiPixels) {}

        static Size Content() { return Size(SizeKind::Content, 0.0f); }
        static Size Fill(float shares = 1.0f) { return Size(SizeKind::Fill, shares); }

    private:
        Size(SizeKind kind, float amount) : Kind(kind), Amount(amount) {}
    };
}
