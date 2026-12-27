#pragma once

#include <functional>
#include <string>

#include <Thane.h>

inline constexpr float Step = 0.125f;

struct Yard {
    Yard() { Area->OnPlay(); }

    Thane::Entity Add(const Thane::Vec3f& place, const std::string& name = "Piece") {
        Thane::Entity entity = Area->CreateEntity(name);
        entity.GetComponent<Thane::TransformComponent>().Translation = place;

        return entity;
    }

    void Run(int steps) {
        for (int i = 0; i < steps; i++)
            Area->OnFixedUpdateRuntime(Step);
    }

    std::function<void()> CountDone() {
        return [this] { Done++; };
    }

    int Done = 0;
    Ref<Thane::Scene> Area = CreateRef<Thane::Scene>(Thane::RenderPassSpecification());
};

inline Thane::Vec3f GetPlace(Thane::Entity entity) {
    return entity.GetWorldTransform().Translation;
}

inline bool IsNear(const Thane::Vec3f& first, const Thane::Vec3f& second) {
    return Thane::Vec3f::Magnitude(first - second) < 0.0001f;
}
