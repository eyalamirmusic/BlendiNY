#pragma once

#include "NearbyItems.h"

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Render/SignalInstance.h>
#include <blendiny/Traffic/RoadGraph.h>

#include <map>

namespace blendiny::City
{
// What a head's yaw alone says about the street whose traffic it stops.
Traffic::StreetAxis axisFacedBy(float headYaw);

// The roads that end at a traffic light. Views the graph, which must outlive it.
class SignalledRoads
{
public:
    explicit SignalledRoads(const Traffic::RoadGraph& graphToUse);

    const Traffic::Road& operator[](Traffic::RoadIndex road) const
    {
        return graph[road];
    }

    // The road whose traffic looks up at a head there: close, and straight ahead.
    std::optional<Traffic::RoadIndex> facedBy(World::PointXZ pole,
                                              float headYaw) const;

private:
    const Traffic::RoadGraph& graph;
    NearbyItems<Traffic::RoadIndex> roadsByEnd;
};

// By the tile that lists the pole.
using TrafficSignals = std::map<World::TileKey, eacp::Vector<Render::SignalPost>>;

// Every pole of the tiles, on the ground. A head shows the light of the road that it
// faces, or goes by its yaw where there is none.
TrafficSignals trafficSignalsOf(const eacp::Vector<World::Tile>& tiles,
                                const Traffic::RoadGraph& graph,
                                const Movement::CollisionWorld& world);

// For SignalRenderer::setPosts().
eacp::Vector<eacp::Vector<Render::SignalInstance>>
    signalInstancesOf(const TrafficSignals& signals);
} // namespace blendiny::City
