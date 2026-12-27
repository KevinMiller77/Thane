#pragma once

#include <Thane.h>

namespace Demo {
    struct Liftable {
        bool FitsInChest = true;
        std::string Sound;

        Fields( FitsInChest, Sound );
    };

    void RegisterCarrying();

    void PlayPickUp(Thane::Entity thing);
    void PlayPutDown(Thane::Entity thing);
    void PickUpOrPutDown(Thane::Entity person);
}
