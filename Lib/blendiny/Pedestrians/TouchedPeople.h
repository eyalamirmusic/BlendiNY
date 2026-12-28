#pragma once

#include "CarInTheWay.h"

#include <cstdint>
#include <map>
#include <optional>

namespace blendiny::Pedestrians
{
// Fades out whoever the player's car reaches because they had no room or no time to
// step aside, and shows them again once it leaves them room. Nobody is ever hurt.
class TouchedPeople
{
public:
    // Call once per frame, with everyone where they are drawn. `car` may be null.
    void update(eacp::Vector<PedestrianAppearance>& people,
                const CarInTheWay* car,
                double citySeconds);

private:
    // From 0 to 1, by the ids of those who are not fully shown.
    std::map<std::uint32_t, double> shares;

    std::optional<double> lastUpdate;
};
} // namespace blendiny::Pedestrians
