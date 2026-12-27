#pragma once

#include <vector>

#include <try_it/station.h>

namespace Demo {
    StationPart MakeKeyStations();
    StationPart MakeMouseStations();
    std::vector<StationPart> ListLaterParts();
}
