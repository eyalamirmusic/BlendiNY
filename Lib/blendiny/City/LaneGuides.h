#pragma once

#include <blendiny/Render/RoadWearMap.h>
#include <blendiny/World/PavementSurvey.h>
#include <blendiny/World/Tile.h>

namespace blendiny::City
{
// A straight line that tyres follow, in world metres.
struct LaneGuide
{
    World::PointXZ start;
    World::PointXZ unitDirection;
    float length = 0.f;

    // Between lines painted on the road, rather than one of the city's traffic lanes,
    // which has a single line for many roads with more lanes. It wins over those.
    bool isPainted = false;

    // Up to Render::LaneCell::mostUse.
    int use = Render::LaneCell::mostUse;

    // Of several painted guides the one that is this many square metres closer wins.
    float headStart = 0.f;
};

// Those of the tile's traffic lanes, then those of its lane markings.
eacp::Vector<LaneGuide> laneGuidesOf(const World::Tile& tile);

// The guides of the whole city, tile by tile.
Render::RoadWearMap roadWearMapOf(const eacp::Vector<LaneGuide>& guides,
                                  const World::PavementSurvey& survey);
} // namespace blendiny::City
