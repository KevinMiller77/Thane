#pragma once

#include <vector>

#include <try_it/station.h>

namespace Demo {
    StationPart MakeKeyStations();
    StationPart MakeMouseStations();
    StationPart MakeScrollStations();
    StationPart MakeLetterStations();
    StationPart MakeMotionStations();
    StationPart MakeTimeStations();
    std::vector<StationPart> ListLaterParts();
}
