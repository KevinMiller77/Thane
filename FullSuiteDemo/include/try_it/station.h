#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Thane.h>
#include <try_it/results.h>

namespace Demo {
    class StationPage;

    enum class StationBelow { Nothing, GameKeys, Scene };

    struct Station {
        std::string Name;
        std::string Title;
        std::string Do;
        std::string Expect;

        std::vector<TryDevice> Devices;
        std::function<void(StationPage&, Thane::Panel&)> Build;
        StationBelow Below = StationBelow::Nothing;

        std::function<std::vector<Ref<Thane::ActionSet>>()> MakeActionSets;
    };

    struct StationPart {
        std::string Title;
        std::vector<Station> Stations;
    };

    const std::vector<StationPart>& GetStationParts();
    std::vector<const Station*> ListStations();
}
