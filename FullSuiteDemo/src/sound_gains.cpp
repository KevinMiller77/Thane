#include <sounds.h>

#include <map>

namespace Demo {
    static const std::map<std::string, float> Gains = {
        { "BarrelPickUp",     0.412f },
        { "BarrelPutDown",    0.646f },
        { "BoilerRoom",       0.160f },
        { "BottlePickUp",     0.881f },
        { "BottlePutDown",    1.216f },
        { "CaveRoom",         0.186f },
        { "ChestLidLifts",    1.109f },
        { "ChestLidShuts",    0.724f },
        { "ChestLidStops",    0.513f },
        { "FarClank1",        0.145f },
        { "FarClank2",        0.153f },
        { "FarClank3",        0.182f },
        { "FootstepMetal1",   1.429f },
        { "FootstepMetal2",   0.881f },
        { "FootstepMetal3",   0.966f },
        { "FootstepMetal4",   0.966f },
        { "FootstepWood1",    0.759f },
        { "FootstepWood2",    0.759f },
        { "FootstepWood3",    1.109f },
        { "FootstepWood4",    0.902f },
        { "GateDoorsMeet",    0.556f },
        { "GateDoorsPart",    0.582f },
        { "GateDoorsStop",    0.638f },
        { "HeroEffort",       0.457f },
        { "KeyPickUp",        0.646f },
        { "KeyPutDown",       1.413f },
        { "RoomChange",       0.490f },
        { "ShowClick",        1.514f },
        { "ShowNo",           0.204f },
        { "ShowYes",          0.343f },
        { "SteamPuff1",       0.211f },
        { "SteamPuff2",       0.457f },
        { "SteamPuff3",       0.299f },
        { "WaterDrip1",       0.343f },
        { "WaterDrip2",       0.422f },
        { "WaterDrip3",       0.442f },
        { "WorkshopRoom",     0.335f },
        { "WorkshopTheme",    0.174f },
        { "WrenchSwing1",     0.468f },
        { "WrenchSwing2",     0.741f },
        { "WrenchSwing3",     0.468f }
    };

    // Written by loudness.py from the loudness of each file, not by hand
    float GetBalancedGain(const std::string& name) {
        const auto gain = Gains.find(name);
        return gain == Gains.end() ? 1.0f : gain->second;
    }
}
