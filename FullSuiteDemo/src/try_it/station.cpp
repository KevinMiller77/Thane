#include <try_it/station.h>

#include <try_it/stations.h>

namespace Demo {
    const std::vector<StationPart>& GetStationParts() {
        static const std::vector<StationPart> s_Parts = {
            MakeKeyStations(), MakeMouseStations(), MakeScrollStations(), MakeLetterStations(), MakeMotionStations(), MakeTimeStations(), MakeWindowStations(), MakeTalkStations(), MakePlayStations(),
            MakePictureStations(), MakePhysicsStations(), MakeSoundStations(), MakeSavedStations(), MakeInputStations()
        };

        return s_Parts;
    }

    std::vector<const Station*> ListStations() {
        std::vector<const Station*> all;
        for (const StationPart& part : GetStationParts()) {
            for (const Station& station : part.Stations)
                all.push_back(&station);
        }

        return all;
    }
}
