#include <doctest/doctest.h>

#include <limits>
#include <vector>

#include <Thane.h>

#include "clicked_page.h"

using namespace Thane;

namespace {
    struct SliderPage : ClickedPage {
        SliderPage() {
            Look bar, knob, none;
            bar.Padding = none.Padding = { 0.0f, 0.0f };
            bar.Size = { 100.0f, 10.0f };
            knob.Size = { 10.0f, 20.0f };
            Window.Style = CreateRef<UIStyle>();
            Window.Style.Get()->SetLook("Slider", none);
            Window.Style.Get()->SetLook("SliderBar", bar);
            Window.Style.Get()->SetLook("SliderKnob", knob);

            Volume.OnChange = [this](float value) { Told.push_back(value); };
            Volume.OnRelease = [this] { Releases++; };
            RunFrame();
        }

        void Drag(float x) {
            PointAt(Vec2f(x, 490.0f));
            RunFrame();
        }

        void PressAt(float x) {
            PointAt(Vec2f(x, 490.0f));
            Press();
            RunFrame();
        }

        Slider& Volume = Window.Add<Slider>();
        std::vector<float> Told;
        int Releases = 0;
    };
}

TEST_SUITE("Slider") {
    TEST_CASE("It is as high as its knob, and the knob lies where the value is") {
        SliderPage page;
        CHECK(page.Volume.GetBox().GetSize() == Vec2f(100.0f, 20.0f));

        page.Volume.Value = 0.25f;
        page.RunFrame();
        const AABB2D& knob = page.Window.Get<Widget>("SliderKnob").GetBox();
        CHECK(knob.Min == Vec2f(20.0f, 480.0f));
        CHECK(knob.Max == Vec2f(30.0f, 500.0f));
    }

    TEST_CASE("A press on the bar brings the knob, dragging moves it, also outside, and letting go is told once") {
        SliderPage page;
        page.PressAt(50.0f);
        CHECK(page.Told == std::vector<float> { 0.5f });
        page.Drag(50.0f);
        CHECK(page.Told.size() == 1);
        page.Drag(75.0f);
        page.Drag(400.0f);
        page.Drag(-10.0f);
        CHECK(page.Told == std::vector<float> { 0.5f, 0.75f, 1.0f, 0.0f });
        CHECK(page.Releases == 0);

        page.Release();
        CHECK(page.Releases == 1);
        page.Drag(50.0f);
        CHECK(page.Volume.Value.Get() == 0.0f);
        CHECK(page.Releases == 1);
    }

    TEST_CASE("A knob that is grabbed beside its middle doesn't jump") {
        SliderPage page;
        page.Volume.Value = 0.5f;
        page.RunFrame();
        page.PressAt(53.0f);
        CHECK(page.Told.empty());
        page.Drag(63.0f);
        CHECK(page.Volume.Value.Get() == doctest::Approx(0.6f));
    }

    TEST_CASE("Between Min and Max in steps, and the end can always be reached") {
        SliderPage page;
        page.Volume.Min = 10.0f;
        page.Volume.Max = 20.0f;
        page.Volume.Step = 3.0f;
        page.PressAt(20.0f);
        CHECK(page.Volume.Value.Get() == 13.0f);
        page.Drag(44.0f);
        CHECK(page.Volume.Value.Get() == 13.0f);
        page.Drag(46.0f);
        CHECK(page.Volume.Value.Get() == 16.0f);
        page.Drag(92.0f);
        CHECK(page.Volume.Value.Get() == 19.0f);
        page.Drag(98.0f);
        CHECK(page.Volume.Value.Get() == 20.0f);
        page.Release();

        page.Volume.Min = 20.0f;
        page.Volume.Max = 10.0f;
        page.RunFrame();
        page.PressAt(29.0f);
        CHECK(page.Volume.Value.Get() == 17.0f);
    }

    TEST_CASE("It follows its function, but while it is dragged the hand counts") {
        SliderPage page;
        float volume = 0.2f;
        page.Volume.Value = [&] { return volume; };
        page.RunFrame();
        CHECK(page.Volume.Value.Get() == 0.2f);

        page.PressAt(80.0f);
        CHECK(page.Volume.Value.Get() == 0.8f);
        page.Drag(80.0f);
        CHECK(page.Volume.Value.Get() == 0.8f);
        page.Release();
        page.RunFrame();
        CHECK(page.Volume.Value.Get() == 0.2f);
    }

    TEST_CASE("A value outside, no number and no range are shown at an end") {
        SliderPage page;
        const auto findKnob = [&](float value) {
            page.Volume.Value = value;
            page.RunFrame();
            return page.Window.Get<Widget>("SliderKnob").GetBox().Max.X - 5.0f;
        };
        CHECK(findKnob(7.0f) == 100.0f);
        CHECK(findKnob(-7.0f) == 0.0f);
        CHECK(findKnob(std::numeric_limits<float>::quiet_NaN()) == 0.0f);

        page.Volume.Max = page.Volume.Min;
        CHECK(findKnob(0.0f) == 0.0f);
        page.PressAt(50.0f);
        CHECK(page.Volume.Value.Get() == 0.0f);
    }

    TEST_CASE("A press on its words does nothing, and one that is cleared can still be pressed") {
        SliderPage page;
        page.Volume.Text = "Volume";
        page.RunFrame();
        page.PressAt(5.0f);
        page.Release();
        CHECK(page.Told.empty());
        CHECK(page.Releases == 0);

        page.Volume.Clear();
        page.Volume.Width = page.Volume.Height = 100.0f;
        page.RunFrame();
        page.PressAt(50.0f);
        page.Release();
        CHECK(page.Told.empty());
    }
}
