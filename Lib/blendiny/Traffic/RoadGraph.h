#pragma once

#include "SignalPhase.h"

#include <blendiny/World/AvenueLanes.h>
#include <blendiny/World/Tile.h>

#include <map>
#include <optional>

namespace blendiny::Traffic
{
// Into RoadGraph::getRoads().
using RoadIndex = int;

enum class Turn
{
    None,
    Left,
    Right
};

// One straight piece of a road, in metres.
struct Leg
{
    World::PointXZ start;

    // Of length 1, towards the leg's end.
    World::PointXZ direction;

    double length = 0.0;

    // From the road's start to the leg's.
    double distance = 0.0;
};

// One lane's centre line, driven from its first leg to its last. Metres and seconds.
struct Road
{
    // Of the World::TrafficLane it was made from.
    int id = 0;

    // Roads of one stream enter a junction side by side and never cross there.
    int stream = 0;

    // The tile that lists the lane. The road may leave it.
    World::TileKey tile;

    // At least one.
    eacp::Vector<Leg> legs;
    double length = 0.0;

    double speed = 0.0;
    StreetAxis axis = StreetAxis::Uptown;

    // The junction at the road's end. Below zero where the city's data has none, but
    // the road crosses another.
    std::optional<int> node;
    bool hasSignal = false;

    // From the road's end back to the stop line.
    double stopDistance = 0.0;

    // From the road's end on to where the junction ends. Below zero when that is
    // before the road's end.
    double clearDistance = 0.0;

    // Roads into other junctions whose vehicles would meet this one's.
    eacp::Vector<RoadIndex> conflicts;

    // Of a vehicle that drives on over the road's end, from this road's start to the
    // successor's. Below zero when it joins the successor far along.
    double metresToSuccessor() const { return length - entryDistance; }

    std::optional<RoadIndex> successor;

    // From the successor's start to where this road leads into it.
    double entryDistance = 0.0;

    // Whether it only joins the successor, which others lead to or which starts
    // before that place.
    bool joinsSuccessor = false;

    // The road that leads to its start, and the roads that join it.
    eacp::Vector<RoadIndex> predecessors;
    eacp::Vector<RoadIndex> joiningRoads;

    // What a car indicates on its way to the successor, at a junction or a merge.
    Turn turn = Turn::None;

    // Where the road starts to bend into another street, from its own start.
    std::optional<double> cornerStart;

    // Where the road starts to move over into its successor, which runs beside it.
    // Vehicles wait there for a gap.
    std::optional<double> mergeStart;

    // The roads beside this one that merge into it. They are not joiningRoads.
    eacp::Vector<RoadIndex> mergingRoads;

    // Where a lane forks, two roads lie on it, one for each way on. Their vehicles
    // are in one queue. The roads before them lead to the first only.
    std::optional<RoadIndex> twin;
    bool isSecondTwin = false;

    // The other road that starts where this one does, after a fork.
    std::optional<RoadIndex> startsBeside;

    // The end of the lane, before any corner.
    World::PointXZ laneEnd;
    World::PointXZ laneEndDirection;

    eacp::Vector<World::ParkingStall> stalls;
};

class ActiveRoads;

struct RoadPlace
{
    RoadIndex road = 0;

    // Metres from the road's start.
    double distance = 0.0;
};

struct RoadPose
{
    World::PointXZ position;

    // Of length 1.
    World::PointXZ direction;
};

// Every road of the city, whether or not it has traffic now. Never changes, so it is
// safe to use from several threads at once.
class RoadGraph
{
public:
    // Without avenue lanes nobody turns at a corner, and no lane has one beside it.
    explicit RoadGraph(const eacp::Vector<World::Tile>& tiles,
                       const World::AvenueLanes& avenueLanes = {});

    const eacp::Vector<Road>& getRoads() const { return roads; }
    const Road& operator[](RoadIndex road) const { return roads[road]; }

    // By the id of its lane.
    std::optional<RoadIndex> find(int id) const;

    // The road itself, or its twin for some of the vehicles, by their number.
    RoadIndex wayOf(int vehicleNumber, RoadIndex road) const;

    // The direction eases through bends, and from one road into the next. A distance
    // off the road counts as its nearest end.
    RoadPose poseAt(RoadPlace place) const;

private:
    void add(Road road);
    void connect(RoadIndex from, RoadIndex to);
    void merge(RoadIndex from, RoadIndex to);
    void fork(RoadIndex first, RoadIndex second);

    // Lets vehicles take turns where a bend brings two lanes of a stream together.
    void separateNarrowLanes();
    bool doTrucksTouch(const ActiveRoads& active, RoadIndex a, RoadIndex b) const;

    const Leg* legBefore(const Road& road, int leg) const;
    const Leg* legAfter(const Road& road, int leg) const;

    eacp::Vector<Road> roads;
    std::map<int, RoadIndex> indicesById;
};
} // namespace blendiny::Traffic
