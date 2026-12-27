#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Thane.h>
#include <try_it/results.h>

namespace Demo {
    class StationPage;

    struct Station {
        std::string Name;
        std::string Title;
        std::string Do;
        std::string Expect;

        std::vector<TryDevice> Devices;
        std::function<void(StationPage&, Thane::Panel&)> Build;
        bool HasGameBelow = false;
    };

    struct StationPart {
        std::string Title;
        std::vector<Station> Stations;
    };

    const std::vector<StationPart>& GetStationParts();
    std::vector<const Station*> ListBuiltStations();
}
