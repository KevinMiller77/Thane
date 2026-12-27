#pragma once

#include <limits>
#include <vector>

namespace Thane {
    struct RoomShare {
        float Shares = 1.0f;
        float Smallest = 0.0f;
        float Largest = std::numeric_limits<float>::infinity();

        float Size = 0.0f;
    };

    void ShareRoom(std::vector<RoomShare>& all, float room);
}
