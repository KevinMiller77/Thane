#pragma once

#include <string>

#include <Thane.h>

namespace Demo {
    Str( Workshop   );
    Str( Cave       );
    Str( BoilerRoom );

    Str( Hero   );
    Str( Friend );
    Str( Chest  );
    Str( Key    );
    Str( Barrel );
    Str( Gate   );

    Str( RedPotion  );
    Str( BluePotion );

    Str( West );
    Str( East );

    namespace SpriteNames {
        constexpr char OpenChest[]   = "ChestOpen";
        constexpr char ClosedChest[] = "ChestClosed";
        constexpr char OpenGate[]    = "GateOpen";
        constexpr char ClosedGate[]  = "GateClosed";
    }

    inline const Thane::Vec2f CarriedPlace = { 0.0f, 1.9f };
    inline const Thane::Vec2f InChestPlace = { 0.0f, 0.45f };
    inline const Thane::Vec2f WestDoor = { 1.7f, 6.0f };
    inline const Thane::Vec2f EastDoor = { 18.3f, 6.0f };

    struct Hits {
        int Left = 3;

        Fields( Left );
    };

    Thane::Entity FindByName(const std::string& name);
    Thane::Entity FindPersistent(const std::string& name);
    Thane::Entity FindCarried(const std::string& name);
    size_t CountCalled(const std::string& name);

    std::string GetIDText(Thane::Entity entity);
    Thane::Vec2f GetPlace(Thane::Entity entity);

    void Place(Thane::Entity entity, const Thane::Vec2f& place);
    void PutInto(Thane::Entity entity, Thane::Entity parent, const Thane::Vec2f& place);
    void ShowSprite(Thane::Entity entity, const std::string& sprite);

    Thane::Entity AddThing(Thane::Scene& scene, const std::string& name, const std::string& sprite, const Thane::Vec2f& place);

    void BuildWorkshop(Thane::Scene& scene);
    void BuildCave(Thane::Scene& scene);
    void BuildBoilerRoom(Thane::Scene& scene);
}
