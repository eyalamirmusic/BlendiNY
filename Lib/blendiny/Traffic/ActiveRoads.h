#pragma once

#include "RoadGraph.h"

namespace blendiny::Traffic
{
struct RoadAhead
{
    RoadIndex road = 0;

    // Metres from the start of the first road to the start of this one. Vehicles that
    // join it farther along drive that much less.
    double distance = 0.0;
};

// The roads near the viewer, which alone have traffic. A link to or from any other
// road counts as absent. Views the graph, which must outlive it.
class ActiveRoads
{
public:
    // None is active at first.
    explicit ActiveRoads(const RoadGraph& graphToUse);

    static ActiveRoads wholeCity(const RoadGraph& graph);

    const RoadGraph& getGraph() const { return graph; }

    bool isActive(RoadIndex road) const { return active[road]; }
    void setActive(RoadIndex road, bool shouldBeActive);

    std::optional<RoadIndex> successor(RoadIndex road) const;
    bool hasPredecessor(RoadIndex road) const;
    bool hasJoiningRoad(RoadIndex road) const;

    // Over road ends too. Without a successor it goes on past the end of its road.
    RoadPlace advance(RoadPlace place, double metres) const;

    // The road and up to `maxSuccessors` after it that start less than `maxDistance`
    // from its start. A road in a closed loop can appear more than once.
    eacp::Vector<RoadAhead>
        walk(RoadIndex road, int maxSuccessors, double maxDistance) const;

private:
    const RoadGraph& graph;
    eacp::Vector<char> active;
};
} // namespace blendiny::Traffic
