#include <doctest/doctest.h>

#include <functional>
#include <string>

#include <Core/LayerStack.h>
#include <Events/WindowEvent.h>

using namespace Thane;

namespace {
    class NamedLayer : public Layer {
    public:
        NamedLayer(const std::string& name, std::string& detached) : Layer(name), m_Detached(detached) {}
        void OnDetach() override { m_Detached += GetName(); }

    private:
        std::string& m_Detached;
    };

    class ChangingLayer : public Layer {
    public:
        ChangingLayer(const std::string& name, std::string& heard) : Layer(name), m_Heard(heard) {}

        void OnPlatformEvent(Event& event) override { Note(OnHear); }
        void OnImGuiRender() override { Note(OnHear); }
        void OnDetach() override { Note(OnEnd); }

        std::function<void()> OnHear, OnEnd;

    private:
        void Note(const std::function<void()>& change) {
            m_Heard += GetName();
            if (change)
                change();
        }

        std::string& m_Heard;
    };

    struct ChangingStack {
        ChangingStack() {
            Layers.PushLayer(Low);
            Layers.PushLayer(Middle);
            Layers.PushOverlay(High);
        }

        std::string Heard;
        Ref<ChangingLayer> Low = CreateRef<ChangingLayer>("L", Heard);
        Ref<ChangingLayer> Middle = CreateRef<ChangingLayer>("M", Heard);
        Ref<ChangingLayer> High = CreateRef<ChangingLayer>("H", Heard);
        LayerStack Layers;
    };
}

TEST_SUITE("LayerStack") {
    TEST_CASE("Every layer is detached once, overlays last") {
        std::string detached;
        {
            LayerStack stack;
            stack.PushOverlay(CreateRef<NamedLayer>("X", detached));
            stack.PushLayer(CreateRef<NamedLayer>("A", detached));
            stack.PushLayer(CreateRef<NamedLayer>("B", detached));
            stack.PushOverlay(CreateRef<NamedLayer>("Y", detached));

            stack.Clear();
            CHECK(stack.GetSize() == 0);
        }

        CHECK(detached == "BAYX");
    }

    TEST_CASE("Layers and overlays share one set of names") {
        LayerStack stack;
        stack.PushLayer(CreateRef<Layer>("Game"));
        stack.PushOverlay(CreateRef<Layer>("Game"));
        stack.PushLayer(CreateRef<Layer>(""));

        CHECK(stack[0]->GetName() == "Game");
        CHECK(stack[1]->GetName() == "Layer");
        CHECK(stack[2]->GetName() == "Game1");
    }

    TEST_CASE("A layer can push and pop others while it hears an event or draws with ImGui") {
        ChangingStack stack;
        const auto pushMany = [&] {
            for (int i = 0; i < 20; i++)
                stack.Layers.PushOverlay(CreateRef<ChangingLayer>("New", stack.Heard));
        };
        WindowFocusEvent event;

        SUBCASE("An event, from the top down") {
            stack.High->OnHear = pushMany;
            stack.Layers.HearPlatformEvent(event);
            CHECK(stack.Heard == "HML");
            CHECK(stack.Layers.GetSize() == 23);
        }
        SUBCASE("An event that ends all of them") {
            stack.High->OnHear = [&] { stack.Layers.Clear(); };
            stack.Layers.HearPlatformEvent(event);
            CHECK(stack.Heard == "HMLH");
        }
        SUBCASE("ImGui, from the bottom up") {
            stack.Low->OnHear = pushMany;
            stack.Layers.RunImGuiRender();
            CHECK(stack.Heard == "LMH");
        }
    }

    TEST_CASE("A layer can pop others and itself in OnDetach, and each ends once") {
        ChangingStack stack;
        SUBCASE("One below it") {
            stack.Middle->OnEnd = [&] { stack.Layers.PopLayer(stack.Low); };
            stack.Layers.PopLayer(stack.Middle);
            CHECK(stack.Heard == "ML");
            CHECK(stack.Layers.GetSize() == 1);
            CHECK(stack.Layers[0] == stack.High);
        }
        SUBCASE("Itself") {
            stack.Middle->OnEnd = [&] { stack.Layers.PopLayer(stack.Middle); };
            stack.High->OnEnd = [&] { stack.Layers.PopOverlay(stack.High); };
            stack.Layers.PopLayer(stack.Middle);
            stack.Layers.PopOverlay(stack.High);
            CHECK(stack.Heard == "MH");
            CHECK(stack.Layers.GetSize() == 1);
        }
        SUBCASE("Another one while all are cleared") {
            stack.Middle->OnEnd = [&] { stack.Layers.PopOverlay(stack.High); };
            stack.Layers.Clear();
            CHECK(stack.Heard == "MHL");
            CHECK(stack.Layers.GetSize() == 0);
        }
    }
}
