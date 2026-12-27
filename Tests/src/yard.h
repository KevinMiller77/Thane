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

    Thane::Entity AddMover(const Thane::Vec3f& place) {
        Thane::Entity entity = Add(place, "Walker");
        entity.AddComponent<Thane::ColliderComponent2D>().Add({ Thane::CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), Thane::CollisionTags::Body, "Feet" });
        entity.AddComponent<Thane::MoverComponent2D>();

        return entity;
    }

    Thane::Entity AddWall(const Thane::Vec3f& place, const Thane::Vec2f& size) {
        Thane::Entity entity = Add(place, "Wall");
        entity.AddComponent<Thane::ColliderComponent2D>().Add({ Thane::CollisionShape2D::Box({ 0.0f, 0.0f }, size), Thane::CollisionTags::Solid, "Side" });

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

struct Ship : Yard {
    Ship() {
        Hull = Add({ 0.0f, 0.0f, 0.0f }, "Ship");
        Hull.AddComponent<Thane::PathComponent>(Thane::Path({ { 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f } }));
    }

    const Thane::Path& GetPath() { return Hull.GetComponent<Thane::PathComponent>().GetPath(); }
    Thane::Vec3f& GetHullPlace() { return Hull.GetComponent<Thane::TransformComponent>().Translation; }

    Thane::Entity Hull;
};

inline Thane::Vec3f GetPlace(Thane::Entity entity) {
    return entity.GetWorldTransform().Translation;
}

inline bool IsNear(const Thane::Vec3f& first, const Thane::Vec3f& second) {
    return Thane::Vec3f::Magnitude(first - second) < 0.0001f;
}

inline Thane::Vec2f GetVelocity(Thane::Entity entity) {
    return entity.GetComponent<Thane::MoverComponent2D>().Velocity;
}
