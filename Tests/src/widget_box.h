#pragma once

#include <doctest/doctest.h>

#include <algorithm>

#include <Thane.h>

struct Block : Thane::Widget {
    explicit Block(const Thane::Vec2f& content = {}) : Content(content) {}

    Thane::Vec2f Content;

protected:
    Thane::Vec2f GetContentSize(const Thane::Vec2f&) const override { return Content; }
};

struct Wrapped : Thane::Widget {
protected:
    Thane::Vec2f GetContentSize(const Thane::Vec2f& room) const override {
        const float width = std::min(room.X, 120.0f);
        return { width, 120.0f / width * 10.0f };
    }
};

inline void CheckBox(const Thane::Widget& widget, float left, float bottom, float width, float height) {
    const Thane::AABB2D& box = widget.GetBox();
    CHECK(box.Min.X == doctest::Approx(left));
    CHECK(box.Min.Y == doctest::Approx(bottom));
    CHECK(box.Max.X - box.Min.X == doctest::Approx(width));
    CHECK(box.Max.Y - box.Min.Y == doctest::Approx(height));
}
