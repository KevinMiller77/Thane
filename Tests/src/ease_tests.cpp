#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include <Motion/Ease.h>

#include "error_log.h"

using namespace Thane;

namespace {
    const std::vector<Ease> All = {
        Ease::Linear,
        Ease::InSine, Ease::OutSine, Ease::InOutSine, Ease::InQuad, Ease::OutQuad, Ease::InOutQuad,
        Ease::InCubic, Ease::OutCubic, Ease::InOutCubic, Ease::InQuart, Ease::OutQuart, Ease::InOutQuart,
        Ease::InExpo, Ease::OutExpo, Ease::InOutExpo, Ease::InBack, Ease::OutBack, Ease::InOutBack,
        Ease::InElastic, Ease::OutElastic, Ease::InOutElastic, Ease::InBounce, Ease::OutBounce, Ease::InOutBounce,
        Ease::Steps(4)
    };
}

TEST_SUITE("Ease") {
    TEST_CASE("Each one is exactly 0 at the start and 1 at the end, and has no jump on the way") {
        for (size_t k = 0; k < All.size(); k++) {
            CAPTURE(k);
            const Ease& ease = All[k];
            CHECK(ease.Apply(0.0f) == 0.0f);
            CHECK(ease.Apply(1.0f) == 1.0f);
            CHECK(ease.Apply(-0.5f) == 0.0f);
            CHECK(ease.Apply(1.5f) == 1.0f);
            if (ease == Ease::Steps(4))
                continue;

            for (int i = 0; i < 1000; i++)
                CHECK(std::abs(ease.Apply((float)(i + 1) / 1000.0f) - ease.Apply((float)i / 1000.0f)) < 0.025f);
        }
    }

    TEST_CASE("In starts slowly, Out ends slowly, and InOut does both") {
        for (size_t i = 1; i + 3 < All.size(); i += 3) {
            CAPTURE(i);
            for (float part : { 0.1f, 0.3f, 0.45f }) {
                CHECK(All[i].Apply(part) < part);
                CHECK(All[i + 1].Apply(part) == doctest::Approx(1.0f - All[i].Apply(1.0f - part)));
                CHECK(All[i + 2].Apply(part) == doctest::Approx(1.0f - All[i + 2].Apply(1.0f - part)));
            }
            CHECK(All[i + 2].Apply(0.5f) == doctest::Approx(0.5f));
        }
    }

    TEST_CASE("They have the form that their names have everywhere") {
        CHECK(Ease::InSine.Apply(0.5f) == doctest::Approx(0.292893f));
        CHECK(Ease::OutQuad.Apply(0.5f) == doctest::Approx(0.75f));
        CHECK(Ease::InOutCubic.Apply(0.25f) == doctest::Approx(0.0625f));
        CHECK(Ease::InQuart.Apply(0.5f) == doctest::Approx(0.0625f));
        CHECK(Ease::InExpo.Apply(0.5f) == doctest::Approx(0.03125f));
        CHECK(Ease::OutBack.Apply(0.5f) == doctest::Approx(1.087697f));
        CHECK(Ease::InOutBack.Apply(0.25f) == doctest::Approx(-0.099682f));
        CHECK(Ease::OutElastic.Apply(0.5f) == doctest::Approx(1.015625f));
        CHECK(Ease::InOutElastic.Apply(0.25f) == doctest::Approx(0.011969f).epsilon(0.001));
        CHECK(Ease::OutBounce.Apply(0.5f) == doctest::Approx(0.765625f));
    }

    TEST_CASE("Steps goes in jumps") {
        const Ease clock = Ease::Steps(4);
        CHECK(clock.Apply(0.24f) == 0.0f);
        CHECK(clock.Apply(0.25f) == 0.25f);
        CHECK(clock.Apply(0.99f) == 0.75f);

        ErrorLog errors;
        CHECK(Ease::Steps(0) == Ease::Steps(1));
        CHECK(errors.Errors.size() == 1);
    }
}
