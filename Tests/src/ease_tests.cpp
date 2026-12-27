#include <doctest/doctest.h>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Storage/FieldsYAML.h>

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

    std::string NameOf(const Ease& ease) { return SaveValue(ease).as<std::string>(); }

    struct Curtain {
        Ease Opening = Ease::OutQuad;
        int Folds = 1;
    };

    class Juggler : public NativeScript {
    protected:
        void OnCreate() override { Ease::Register("TestJuggle", [this](float part) { return part * m_Height; }); }

    private:
        float m_Height = 0.5f;
    };

    Ease LoadEase(const std::string& text) {
        Ease loaded = Ease::InQuad;
        LoadValue(YAML::Load(text), loaded);

        return loaded;
    }
}

TEST_SUITE("Ease") {
    TEST_CASE("Each one is exactly 0 at the start and 1 at the end, and has no jump on the way") {
        for (const Ease& ease : All) {
            CAPTURE(NameOf(ease));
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
            CAPTURE(NameOf(All[i]));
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

    TEST_CASE("A game can add its own, and each is known by its name in a file") {
        const Ease wobble = Ease::Register("TestWobble", [](float part) { return part * part * 3.0f; });
        CHECK(wobble.Apply(0.5f) == 0.75f);
        CHECK(wobble.Apply(1.0f) == 1.0f);
        CHECK(NameOf(Ease::OutBack) == "OutBack");
        CHECK(NameOf(Ease::Linear) == "Linear");
        CHECK(NameOf(Ease::Steps(12)) == "Steps(12)");

        CHECK(LoadEase("TestWobble") == wobble);
        for (const Ease& ease : All)
            CHECK(LoadEase(NameOf(ease)) == ease);

        ErrorLog errors;
        CHECK(Ease::Register("TestWobble", [](float part) { return part; }) == wobble);
        CHECK(Ease::Register("OutBack", [](float part) { return part; }) == Ease::OutBack);
        CHECK(Ease::Register("Nothing", nullptr) == Ease::Linear);
        REQUIRE(errors.Errors.size() == 3);
        CHECK(errors.Errors[0].find("TestWobble can't be registered, because the name is taken") != std::string::npos);
        CHECK(errors.Errors[1].find("the name is taken") != std::string::npos);
        CHECK(errors.Errors[2].find("Nothing can't be registered, because it has no function") != std::string::npos);
    }

    TEST_CASE("When the game closes, what their functions have captured is gone") {
        Ref<int> curve = CreateRef<int>(1);
        const std::weak_ptr<int> captured = curve;
        const Ease kept = Ease::Register("TestClosing", [curve](float part) { return part * part; });
        curve = nullptr;
        CHECK_FALSE(captured.expired());

        Ease::ForgetFunctions();
        CHECK(captured.expired());
        CHECK(NameOf(kept) == "TestClosing");
        CHECK(Ease::Register("TestClosing", [](float part) { return part * 0.5f; }) == kept);
        CHECK(kept.Apply(0.5f) == 0.25f);
    }

    TEST_CASE("One that a script gives is Linear once the script is gone, with one error, and then its name is free again") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity juggler = scene->CreateEntity("Juggler");
        juggler.AddComponent<NativeScriptComponent>().Bind<Juggler>();
        scene->OnPlay();
        scene->OnUpdateRuntime(0.0f);
        const Ease juggle = LoadEase("TestJuggle");
        CHECK(juggle.Apply(0.5f) == 0.25f);

        ErrorLog errors;
        scene->RemoveEntity(juggler);
        CHECK(juggle.Apply(0.5f) == 0.5f);
        CHECK(juggle.Apply(0.25f) == 0.25f);
        CHECK(NameOf(juggle) == "TestJuggle");
        REQUIRE(errors.Errors.size() == 1);
        CHECK(errors.Errors[0].find("TestJuggle is Linear now") != std::string::npos);

        Entity next = scene->CreateEntity("Next");
        next.AddComponent<NativeScriptComponent>().Bind<Juggler>();
        scene->OnUpdateRuntime(0.0f);
        CHECK(juggle.Apply(0.5f) == 0.25f);
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("A component can have one, and it is saved and loaded with it") {
        const YAML::Node saved = SaveValue(Curtain { Ease::InOutBounce, 3 });
        CHECK(saved["Opening"].as<std::string>() == "InOutBounce");

        Curtain loaded;
        LoadValue(saved, loaded);
        CHECK(loaded.Opening == Ease::InOutBounce);
        CHECK(loaded.Folds == 3);
    }

    TEST_CASE("A name that nobody knows is Linear, and an error with the closest one, but saving keeps it") {
        ErrorLog errors;
        const Ease typo = LoadEase("OutBak");
        CHECK(typo.Apply(0.3f) == 0.3f);
        CHECK(LoadEase("Steps(four)").Apply(0.3f) == 0.3f);
        REQUIRE(errors.Errors.size() == 2);
        CHECK(errors.Errors[0].find("Did you mean OutBack?") != std::string::npos);

        CHECK(NameOf(typo) == "OutBak");
        CHECK(LoadEase("OutBak") == typo);
        CHECK(errors.Errors.size() == 3);
        CHECK(Ease::Register("OutBak", [](float part) { return part * part; }) == typo);
        CHECK(typo.Apply(0.5f) == 0.25f);
    }
}
