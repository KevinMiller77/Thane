#include <try_it/station.h>

#include <try_it/stations.h>

namespace Demo {
    static std::vector<StationPart> MakeParts() {
        std::vector<StationPart> parts = { MakeKeyStations(), MakeMouseStations(), MakeScrollStations(), MakeLetterStations(), MakeMotionStations(), MakeTimeStations() };
        const std::vector<StationPart> later = ListLaterParts();
        parts.insert(parts.end(), later.begin(), later.end());

        return parts;
    }

    const std::vector<StationPart>& GetStationParts() {
        static const std::vector<StationPart> s_Parts = MakeParts();
        return s_Parts;
    }

    std::vector<const Station*> ListBuiltStations() {
        std::vector<const Station*> built;
        for (const StationPart& part : GetStationParts()) {
            for (const Station& station : part.Stations) {
                if (station.Build)
                    built.push_back(&station);
            }
        }

        return built;
    }
}
