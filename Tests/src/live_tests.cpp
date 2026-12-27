#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Thane.h>

using namespace Thane;

namespace {
    Live<float>* s_Shown = nullptr;

    class FuelGauge : public NativeScript {
    protected:
        void OnCreate() override {
            *s_Shown = [this] { return m_Left; };
        }

        void OnFixedUpdate(float dt) override { m_Left -= dt; }

    private:
        float m_Left = 1.0f;
    };

    bool IsOpen() { return true; }

    struct Menu {
        bool HasSaves() { return false; }
    };

    const auto s_NeedsMenu = [](Menu&) { return false; };

    template<typename T, typename Given>
    concept Takes = requires(Live<T> live, Given given) { live = given; };

    static_assert(Takes<float, int>);
    static_assert(Takes<std::string, const char*>);
    static_assert(Takes<bool, decltype(&IsOpen)>);
    static_assert(Takes<bool, bool>);
    static_assert(!Takes<bool, void (*)()>);
    static_assert(!Takes<bool, decltype(&Menu::HasSaves)>);
    static_assert(!Takes<bool, decltype(s_NeedsMenu)>);
    static_assert(!Takes<bool, const char*>);
    static_assert(!Takes<bool, std::function<std::string()>>);
    static_assert(!Takes<float, std::string>);
}

TEST_SUITE("Live") {
    TEST_CASE("A fixed value stays") {
        Live<float> value = 0.5f;
        value.Update();
        CHECK(value.Get() == 0.5f);

        value = 0.75f;
        CHECK(value.Get() == 0.75f);
        CHECK(Live<int>().Get() == 0);
    }

    TEST_CASE("A function is asked at each update, and only then") {
        int asked = 0;
        Live<int> value = [&] { return ++asked; };
        CHECK(asked == 0);

        value.Update();
        CHECK(value.Get() == 1);
        CHECK(value.Get() == 1);

        value.Update();
        CHECK(value.Get() == 2);
    }

    TEST_CASE("A new function keeps the value until it is asked, and a new value ends the function") {
        Live<std::string> text = "Paused";
        text = [] { return "Lap 2"; };
        CHECK(text.Get() == "Paused");

        text.Update();
        CHECK(text.Get() == "Lap 2");

        text = "Finished";
        text.Update();
        CHECK(text.Get() == "Finished");
    }

    TEST_CASE("A value can be written in braces") {
        Live<Vec4f> color = [] { return Vec4f(0.0f, 0.0f, 0.0f, 1.0f); };
        color = { 1.0f, 0.5f, 0.25f, 1.0f };
        color.Update();
        CHECK(color.Get().Y == 0.5f);
    }

    TEST_CASE("What a function assigns to its own value counts, and not its answer") {
        Live<std::string> text;
        text = [&] {
            text = "Finished";
            return "Lap 2";
        };

        text.Update();
        CHECK(text.Get() == "Finished");
        text.Update();
        CHECK(text.Get() == "Finished");

        text = [&] {
            text = [] { return "Lap 3"; };
            return "Lap 2";
        };
        text.Update();
        CHECK(text.Get() == "Finished");
        text.Update();
        CHECK(text.Get() == "Lap 3");
    }

    TEST_CASE("A function for true or false is asked, and isn't itself true") {
        Live<bool> isShown = [] { return false; };
        isShown.Update();
        CHECK_FALSE(isShown.Get());

        isShown = IsOpen;
        isShown.Update();
        CHECK(isShown.Get());
    }

    TEST_CASE("The last value stays when the script of the function goes") {
        Live<float> shown;
        s_Shown = &shown;

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity car = scene->CreateEntity("Car");
        car.AddComponent<NativeScriptComponent>().Bind<FuelGauge>();
        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.25f);
        shown.Update();
        CHECK(shown.Get() == 0.75f);

        scene->OnFixedUpdateRuntime(0.25f);
        scene->RemoveEntity(car);
        shown.Update();
        CHECK(shown.Get() == 0.75f);
    }
}
