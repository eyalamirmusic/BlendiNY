#pragma once

#include <blendiny/Movement/PlanVector.h>

namespace blendiny::Pedestrians
{
// How many people come to a crosswalk.
struct CrossingDemand
{
    static constexpr auto usualMostPerPath = 3;

    bool isBusy() const { return level > 0.0; }

    // From 0, where people come now and then, to 1.
    double level = 0.0;

    int mostPerPath = usualMostPerPath;

    // Where the next one comes only once the one before has left the kerb.
    bool hasSmallCorners = false;
};

// Of a crosswalk of the tiles. Metres.
CrossingDemand crossingDemandAt(Movement::PlanVector centre, double halfDepth);

// Of the crosswalks round the SoHo junction with this centre.
CrossingDemand sohoCrossingDemandAt(Movement::PlanVector junction);
} // namespace blendiny::Pedestrians
