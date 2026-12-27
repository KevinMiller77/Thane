#include "ShareRoom.h"

#include <algorithm>
#include <utility>

namespace Thane {
    // One that reaches its smallest or largest size leaves the others less or more, so they share again without it
    void ShareRoom(std::vector<RoomShare>& all, float room) {
        std::vector<RoomShare*> open;
        for (RoomShare& share : all) {
            share.Shares = std::max(share.Shares, 0.0f);
            open.push_back(&share);
        }

        while (!open.empty()) {
            float shares = 0.0f;
            for (const RoomShare* share : open)
                shares += share->Shares;

            const float each = shares > 0.0f ? std::max(room, 0.0f) / shares : 0.0f;

            float added = 0.0f;
            std::vector<float> changes;
            for (RoomShare* share : open) {
                const float wished = each * share->Shares;
                share->Size = std::max(std::min(wished, share->Largest), share->Smallest);
                changes.push_back(share->Size - wished);
                added += changes.back();
            }

            std::vector<RoomShare*> stillOpen;
            for (size_t i = 0; i < open.size(); i++) {
                if ((added > 0.0f && changes[i] <= 0.0f) || (added < 0.0f && changes[i] >= 0.0f))
                    stillOpen.push_back(open[i]);
                else
                    room -= open[i]->Size;
            }

            open = std::move(stillOpen);
        }
    }
}
