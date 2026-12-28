#include "LayerStack.h"

#include <Scene/RunningScript.h>
#include <Utils/UsedNames.h>

namespace Thane {
    static constexpr char s_DefaultLayerName[] = "Layer";

    void LayerStack::MakeNameUnique(Layer& layer) const
    {
        UsedNames used;
        for (const Ref<Layer>& other : layers)
            used.Add(other->GetName());

        layer.SetName(used.FindFree(layer.GetName(), s_DefaultLayerName));
    }

    // What the layer gives here is its own, also when a script pushes it
    void LayerStack::Attach(Layer& layer) const
    {
        RunningScript noScript(nullptr);
        layer.RunAttach();
    }

    LayerStack::~LayerStack()
    {
        Clear();
    }

    void LayerStack::Clear()
    {
        while (layerInsertIndex > 0)
            PopLayer(layers[layerInsertIndex - 1]);

        while (!layers.empty())
            PopOverlay(layers.back());
    }

    void LayerStack::StartFrame() const
    {
        for (const Ref<Layer>& layer : layers)
            layer->StartFrame();
    }

    // Over a copy, because a layer can push and pop in it, also itself
    void LayerStack::RunFixedUpdate(float dt) const
    {
        for (const Ref<Layer>& layer : std::vector<Ref<Layer>>(layers))
            layer->RunFixedUpdate(dt);
    }

    void LayerStack::RunUpdate(float ts) const
    {
        for (const Ref<Layer>& layer : std::vector<Ref<Layer>>(layers))
            layer->RunUpdate(ts);
    }

    void LayerStack::RunImGuiRender() const
    {
        for (const Ref<Layer>& layer : std::vector<Ref<Layer>>(layers))
            layer->RunImGuiRender();
    }

    // From the top down, until one has handled it
    void LayerStack::HearPlatformEvent(Event& event) const
    {
        const std::vector<Ref<Layer>> fromTop(layers.rbegin(), layers.rend());
        for (const Ref<Layer>& layer : fromTop)
        {
            if (event.IsHandled())
                return;

            layer->HearPlatformEvent(event);
        }
    }

    void LayerStack::PushLayer(Ref<Layer> layer)
    {
        MakeNameUnique(*layer);
        layers.emplace(layers.begin() + layerInsertIndex, layer);
        layerInsertIndex++;

        Attach(*layer);
    }

    void LayerStack::PushOverlay(Ref<Layer> overlay)
    {
        MakeNameUnique(*overlay);
        layers.emplace_back(overlay);

        Attach(*overlay);
    }

    // Out of the list first, because in OnDetach a layer can push and pop others, or itself once more
    void LayerStack::PopLayer(Ref<Layer> layer)
    {
        auto it = std::find(layers.begin(), layers.begin() + layerInsertIndex, layer);
        if (it != layers.begin() + layerInsertIndex)
        {
            layers.erase(it);
            layerInsertIndex--;
            layer->RunDetach();
        }
    }

    void LayerStack::PopOverlay(Ref<Layer> overlay)
    {
        auto it = std::find(layers.begin() + layerInsertIndex, layers.end(), overlay);
        if (it != layers.end())
        {
            layers.erase(it);
            overlay->RunDetach();
        }
    }
}