#pragma once

#include <Thane.h>

namespace Demo {
    struct Liftable {
        bool FitsInChest = true;

        Fields( FitsInChest );
    };

    void RegisterCarrying();

    void PickUpOrPutDown(Thane::Entity person);
}
