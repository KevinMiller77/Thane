#include <doctest/doctest.h>

#include <limits>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace {
    const Vec2f s_FullHD = { 1920.0f, 1080.0f };

    struct UsualSettingsAfter {
        ~UsualSettingsAfter() { UISettings::Use({}); }
    };

    struct InfoLog {
        InfoLog() {
            Sink = Log::AddSink([this](LogLevel level, const char* text) { Lines += level == LogLevel::Info; }, false);
        }

        ~InfoLog() { Log::RemoveSink(Sink); }

        int Lines = 0;
        uint32_t Sink = 0;
    };

    UISettings MadeFor(const Vec2i& designSize, UIFit fit) {
        UISettings settings;
        settings.DesignSize = designSize;
        settings.Fit = fit;

        return settings;
    }

    UISettings InWholeSteps(const Vec2i& designSize) {
        UISettings settings = MadeFor(designSize, UIFit::Height);
        settings.WholeSteps = true;

        return settings;
    }
}

TEST_SUITE("UISettings") {
    TEST_CASE("In the window it is made for, a UI pixel is a real one") {
        for (UIFit fit : { UIFit::Height, UIFit::Width, UIFit::Both })
            CHECK(MadeFor({ 1920, 1080 }, fit).GetRealPixelsPerUIPixel(s_FullHD) == 1.0f);
    }

    TEST_CASE("Fit says which side always fits") {
        const Vec2f wide = { 3840.0f, 1080.0f };
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Height).GetRealPixelsPerUIPixel(wide) == 1.0f);
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Width).GetRealPixelsPerUIPixel(wide) == 2.0f);
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Both).GetRealPixelsPerUIPixel(wide) == 1.0f);

        const Vec2f tall = { 960.0f, 2160.0f };
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Height).GetRealPixelsPerUIPixel(tall) == 2.0f);
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Width).GetRealPixelsPerUIPixel(tall) == 0.5f);
        CHECK(MadeFor({ 1920, 1080 }, UIFit::Both).GetRealPixelsPerUIPixel(tall) == 0.5f);
    }

    TEST_CASE("Without whole steps, every size between is used") {
        CHECK(MadeFor({ 640, 360 }, UIFit::Height).GetRealPixelsPerUIPixel({ 960.0f, 540.0f }) == 1.5f);
    }

    TEST_CASE("Whole steps count real pixels and never go past what fits") {
        const UISettings settings = InWholeSteps({ 640, 360 });
        CHECK(settings.GetRealPixelsPerUIPixel({ 640.0f, 360.0f }) == 1.0f);
        CHECK(settings.GetRealPixelsPerUIPixel({ 1280.0f, 719.0f }) == 1.0f);
        CHECK(settings.GetRealPixelsPerUIPixel({ 1280.0f, 720.0f }) == 2.0f);
        CHECK(settings.GetRealPixelsPerUIPixel({ 2560.0f, 1440.0f }) == 4.0f);
    }

    TEST_CASE("A window smaller than the design is shrunk without steps, and the log says so once") {
        UsualSettingsAfter usual;
        UISettings settings = InWholeSteps({ 640, 360 });
        REQUIRE(UISettings::Use(settings));

        InfoLog log;
        CHECK(settings.GetRealPixelsPerUIPixel({ 480.0f, 270.0f }) == 0.75f);
        CHECK(settings.GetRealPixelsPerUIPixel({ 320.0f, 180.0f }) == 0.5f);
        CHECK(log.Lines == 1);

        settings.Scale = 1.25f;
        REQUIRE(UISettings::Use(settings));
        CHECK(settings.GetRealPixelsPerUIPixel({ 320.0f, 180.0f }) == 0.625f);
        CHECK(log.Lines == 1);

        settings.DesignSize = { 1280, 720 };
        REQUIRE(UISettings::Use(settings));
        settings.GetRealPixelsPerUIPixel({ 320.0f, 180.0f });
        CHECK(log.Lines == 2);
    }

    TEST_CASE("In a small window, a player's scale still gets whole steps from one real pixel on") {
        UISettings settings = InWholeSteps({ 1000, 1000 });
        settings.Scale = 1.5f;
        CHECK(settings.GetRealPixelsPerUIPixel({ 600.0f, 600.0f }) == doctest::Approx(0.9f));
        CHECK(settings.GetRealPixelsPerUIPixel({ 990.0f, 990.0f }) == 1.0f);
        CHECK(settings.GetRealPixelsPerUIPixel({ 1000.0f, 1000.0f }) == 1.0f);
    }

    TEST_CASE("The player makes everything bigger or smaller") {
        UISettings smooth;
        smooth.Scale = 1.25f;
        CHECK(smooth.GetRealPixelsPerUIPixel(s_FullHD) == 1.25f);

        UISettings steps = InWholeSteps({ 640, 360 });
        steps.Scale = 1.5f;
        CHECK(steps.GetRealPixelsPerUIPixel({ 1280.0f, 720.0f }) == 3.0f);
        CHECK(steps.GetRealPixelsPerUIPixel(s_FullHD) == 4.0f);

        steps.Scale = 1.49999f;
        CHECK(steps.GetRealPixelsPerUIPixel({ 1280.0f, 720.0f }) == 3.0f);

        steps.Scale = 0.25f;
        CHECK(steps.GetRealPixelsPerUIPixel({ 1280.0f, 720.0f }) == 1.0f);
    }

    TEST_CASE("The size of the text doesn't change the size of the rest") {
        UISettings settings;
        settings.TextScale = 2.0f;
        CHECK(settings.GetRealPixelsPerUIPixel(s_FullHD) == 1.0f);
    }

    TEST_CASE("A window without any height still gives a size to divide by") {
        CHECK(UISettings().GetRealPixelsPerUIPixel({ 1920.0f, 0.0f }) == 1.0f);
        CHECK(InWholeSteps({ 640, 360 }).GetRealPixelsPerUIPixel({ 0.0f, 0.0f }) == 1.0f);
    }

    TEST_CASE("Settings that can't work are errors that name them, and the ones before stay") {
        UsualSettingsAfter usual;
        REQUIRE(UISettings::Use(MadeFor({ 640, 360 }, UIFit::Both)));
        CHECK(UISettings::GetCurrent().DesignSize == Vec2i(640, 360));

        UISettings wrong;
        wrong.DesignSize = { 1920, 0 };
        CHECK(wrong.FindProblems() == std::vector<std::string> { "DesignSize must be above 0 in both directions" });

        for (float number : { 0.0f, -1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() }) {
            wrong = {};
            wrong.Scale = number;
            CHECK(wrong.FindProblems() == std::vector<std::string> { "Scale must be a number above 0" });

            wrong = {};
            wrong.TextScale = number;
            CHECK(wrong.FindProblems() == std::vector<std::string> { "TextScale must be a number above 0" });
        }

        for (float number : { 0.0f, -0.1f, std::numeric_limits<float>::quiet_NaN() }) {
            UISettings loud;
            loud.SoundVolume = number;
            CHECK(loud.FindProblems().empty() == (number == 0.0f));
        }

        ErrorLog log;
        CHECK_FALSE(UISettings::Use(wrong));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("TextScale") != std::string::npos);
        CHECK(UISettings::GetCurrent().DesignSize == Vec2i(640, 360));
    }
}
