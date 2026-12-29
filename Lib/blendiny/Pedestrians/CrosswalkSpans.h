#pragma once

#include "CrossingDemand.h"

#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/Movement/PlanVector.h>
#include <blendiny/Traffic/SignalPhase.h>
#include <blendiny/World/Soho.h>
#include <blendiny/World/Tile.h>

namespace blendiny::Pedestrians
{
// A signalled crosswalk that people could cross on. Metres.
struct CrosswalkSpan
{
    Movement::PlanVector centre;

    // Of length 1, in the direction in which people walk.
    Movement::PlanVector along;

    // From the centre to where the road ends on either side, going by the crosswalk's
    // record.
    double halfLength = 0.0;

    // From the centre, along `along`, to the places from which to look for the kerbs.
    double start = 0.0;
    double end = 0.0;

    // Half of what a car drives over.
    double halfDepth = 0.0;

    // The street whose green its walkers follow.
    Traffic::StreetAxis axis = Traffic::StreetAxis::Uptown;

    CrossingDemand demand {};

    // Whether there was room for all its stripes.
    bool isWhole = true;

    // Whether people may walk on along the pavement where no route is near.
    bool mayLeaveRoutes = false;
};

// Those of the tiles' own crosswalks, in the order of the tiles.
eacp::Vector<CrosswalkSpan> crosswalkSpansOf(const eacp::Vector<World::Tile>& tiles,
                                             const Movement::GroundLevels& ground);

// On all four sides of SoHo's junctions, for which the tiles have no records. The
// middle streets have no lights of their own, but people keep to the city's cycle.
eacp::Vector<CrosswalkSpan> sohoCrosswalkSpans(const World::Soho& soho);
} // namespace blendiny::Pedestrians
