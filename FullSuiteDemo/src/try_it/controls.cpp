#include <try_it/controls.h>

#include <cstdio>

#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Column& AddMiddleColumn(Widget& parent) {
        Column& column = parent.Add<Column>();
        column.Place = Place::Center;
        column.Gap = UsualGap;

        return column;
    }

    Row& AddControlRow(Widget& parent) {
        Row& row = parent.Add<Row>();
        row.Gap = UsualGap;
        row.Align = Align::Center;

        return row;
    }

    Slider& AddSlider(Widget& parent, const std::string& name) {
        Slider& slider = parent.Add<Slider>(name);
        slider.OnChange = [name](float value) { TryIt::Saw(name + " is " + DescribeNumber(value)); };
        slider.OnRelease = [name] { TryIt::Saw(name + " let go"); };

        return slider;
    }

    Choice& AddChoice(Widget& parent, const std::string& name, const std::vector<Text>& options) {
        Choice& choice = parent.Add<Choice>(name);
        choice.Options = options;
        choice.OnChange = [name, options](size_t option) { TryIt::Saw(name + " is " + options[option].Get()); };

        return choice;
    }

    std::string DescribeNumber(float number) {
        char text[16] = {};
        std::snprintf(text, sizeof(text), "%.2f", number);

        return text;
    }
}
