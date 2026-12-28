#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Thane.h>

namespace Demo {
    inline constexpr float UsualGap = 12.0f;
    inline constexpr float ButtonWidth = 360.0f;
    inline constexpr float WordSize = 26.0f;

    inline const Thane::Vec4f WordColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    inline const Thane::Vec4f BoxColor = { 0.13f, 0.2f, 0.36f, 1.0f };

    Thane::Column& AddMiddleColumn(Thane::Widget& parent);
    Thane::Row& AddControlRow(Thane::Widget& parent);
    Thane::Slider& AddSlider(Thane::Widget& parent, const std::string& name);
    Thane::Choice& AddChoice(Thane::Widget& parent, const std::string& name, const std::vector<Thane::Text>& options);

    Thane::Choice& AddChoiceFor(Thane::Widget& parent, const std::string& name, const std::vector<Thane::Text>& options, const std::function<void(size_t)>& onChange);
    Thane::Toggle& AddToggle(Thane::Widget& parent, const std::string& name, bool isOn, const std::function<void(bool)>& onChange);
    Thane::Slider& AddSliderFor(Thane::Widget& parent, const std::string& name, float from, float to, float value, const std::function<void(float)>& onChange);

    std::string DescribeNumber(float number);
}
