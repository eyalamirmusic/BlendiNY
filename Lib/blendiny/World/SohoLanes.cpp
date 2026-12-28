// Ported from Manhattan's districts/sohoTraffic.js, Copyright (c) 2026 Blendi, under
// the MIT License. See THIRD_PARTY.md.

#include "SohoLanes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace blendiny::World
{
namespace
{
using Path = eacp::Vector<PointXZ>;

// From Thompson Street to Crosby Street, the first and last outside the district.
constexpr auto numAvenues = 7;
constexpr auto thompsonColumn = 0;
constexpr auto westBroadwayColumn = 1;
constexpr auto broadwayColumn = 5;
constexpr auto crosbyColumn = 6;

// The middles of the avenues inside the district.
constexpr auto westBroadwayX = -150.f;
constexpr auto broadwayX = 160.f;
constexpr auto avenueMiddles =
    std::array {westBroadwayX, -75.f, 0.f, 75.f, broadwayX};

constexpr auto broomeStreetIndex = 2;

struct CrossStreet
{
    int firstId = 0;
    float z = 0.f;
    float speed = 0.f;
    bool isEastbound = false;

    // The tiles' lanes before and after it.
    int entry = 0;
    int exit = 0;

    // The tiles' junctions at its ends.
    int thompsonNode = 0;
    int crosbyNode = 0;

    PointXZ westEnd;
    PointXZ eastEnd;

    // Where it bends towards its two ends.
    float zNearThompson = 0.f;

    // Where the district's road ends. Further south than in the original on two
    // streets, because there the tiles' kerb steps into their lanes.
    float zAtDistrictEdge = 0.f;
    float zPastBroadway = 0.f;
    float zNearCrosby = 0.f;
};

// From north to south.
const auto crossStreets = std::array {CrossStreet {.firstId = 93000,
                                                   .z = -315.f,
                                                   .speed = 7.64f,
                                                   .isEastbound = false,
                                                   .entry = 5975,
                                                   .exit = 4832,
                                                   .thompsonNode = 2770,
                                                   .crosbyNode = 1205,
                                                   .westEnd = {-225.19f, -314.99f},
                                                   .eastEnd = {238.66f, -316.75f},
                                                   .zNearThompson = -314.61f,
                                                   .zAtDistrictEdge = -315.f,
                                                   .zPastBroadway = -313.7f,
                                                   .zNearCrosby = -314.8f},
                                      CrossStreet {.firstId = 93010,
                                                   .z = -154.f,
                                                   .speed = 7.64f,
                                                   .isEastbound = true,
                                                   .entry = 3786,
                                                   .exit = 1819,
                                                   .thompsonNode = 1672,
                                                   .crosbyNode = 1204,
                                                   .westEnd = {-223.74f, -152.41f},
                                                   .eastEnd = {238.24f, -156.07f},
                                                   .zNearThompson = -152.14f,
                                                   .zAtDistrictEdge = -153.4f,
                                                   .zPastBroadway = -152.5f,
                                                   .zNearCrosby = -153.75f},
                                      CrossStreet {.firstId = 93020,
                                                   .z = 10.f,
                                                   .speed = 8.81f,
                                                   .isEastbound = false,
                                                   .entry = 8167,
                                                   .exit = 5447,
                                                   .thompsonNode = 157,
                                                   .crosbyNode = 1588,
                                                   .westEnd = {-224.55f, 6.01f},
                                                   .eastEnd = {237.72f, 9.55f},
                                                   .zNearThompson = 7.84f,
                                                   .zAtDistrictEdge = 10.f,
                                                   .zPastBroadway = 11.1f,
                                                   .zNearCrosby = 9.7f},
                                      CrossStreet {.firstId = 93030,
                                                   .z = 135.f,
                                                   .speed = 7.64f,
                                                   .isEastbound = true,
                                                   .entry = 10140,
                                                   .exit = 15435,
                                                   .thompsonNode = 2022,
                                                   .crosbyNode = 1587,
                                                   .westEnd = {-224.83f, 131.35f},
                                                   .eastEnd = {237.27f, 138.53f},
                                                   .zNearThompson = 134.56f,
                                                   .zAtDistrictEdge = 137.3f,
                                                   .zPastBroadway = 140.15f,
                                                   .zNearCrosby = 139.6f}};

struct Avenue
{
    int firstId = 0;
    int column = 0;
    float x = 0.f;
    float speed = 0.f;
    bool isSouthbound = false;

    int entry = 0;
    int exit = 0;

    // To its first cross street, and on from its last.
    Path lead;
    Path tail;
};

eacp::Vector<Avenue> throughAvenues()
{
    constexpr auto narrowStreetSpeed = 6.63f;

    return {{.firstId = 93100,
             .column = westBroadwayColumn,
             .x = -148.4f,
             .speed = 7.6f,
             .isSouthbound = false,
             .entry = 3615,
             .exit = 447,
             .lead = {{-152.11f, 200.92f}, {-150.7f, 174.f}, {-148.4f, 144.f}},
             .tail = {{-148.4f, -315.f}, {-148.4f, -346.f}, {-149.77f, -387.74f}}},
            {.firstId = 93300,
             .column = 2,
             .x = -75.f,
             .speed = narrowStreetSpeed,
             .isSouthbound = true,
             .entry = 3963,
             .exit = 4585,
             .lead = {{-74.59f, -387.11f}, {-75.f, -336.f}},
             .tail = {{-75.f, 135.f}, {-75.f, 145.f}, {-76.64f, 210.51f}}},
            {.firstId = 93400,
             .column = 3,
             .x = 0.f,
             .speed = narrowStreetSpeed,
             .isSouthbound = false,
             .entry = 8854,
             .exit = 5368,
             .lead = {{-0.93f, 215.36f}, {0.f, 146.f}},
             .tail = {{0.f, -315.f}, {0.f, -329.f}, {0.87f, -386.76f}}},
            {.firstId = 93500,
             .column = 4,
             .x = 75.f,
             .speed = narrowStreetSpeed,
             .isSouthbound = true,
             .entry = 3005,
             .exit = 10025,
             .lead = {{76.71f, -386.33f}, {75.f, -334.f}},
             .tail = {{75.f, 135.f}, {75.f, 145.f}, {74.73f, 194.54f}}},
            {.firstId = 93800,
             .column = broadwayColumn,
             .x = 161.585f,
             .speed = 9.35f,
             .isSouthbound = true,
             .entry = 3434,
             .exit = 6151,
             .lead = {{161.32f, -385.28f}, {161.8f, -349.f}, {161.8f, -328.f}},
             .tail = {{161.585f, 135.f},
                      {161.28f, 145.f},
                      {160.31f, 166.f},
                      {159.21f, 196.68f}}}};
}

int nodeAt(int street, int column)
{
    constexpr auto firstOwnNode = 97000;

    if (column == thompsonColumn)
        return crossStreets[street].thompsonNode;

    if (column == crosbyColumn)
        return crossStreets[street].crosbyNode;

    return firstOwnNode + street * 10 + column;
}

float stopDistanceBefore(int column)
{
    if (column == westBroadwayColumn || column == broadwayColumn)
        return 13.6f;

    return column == thompsonColumn || column == crosbyColumn ? 10.8f : 8.9f;
}

TrafficLane laneFrom(int id, int next, float speed, Path path)
{
    auto lane = TrafficLane {};
    lane.id = id;
    lane.next = next;
    lane.speed = speed;
    lane.path = std::move(path);
    return lane;
}

void setSignal(TrafficLane& lane, int node, float stopDistance)
{
    lane.node = node;
    lane.hasSignal = true;
    lane.stopDistance = stopDistance;
}

// Eastbound, from the avenue `block` to the one after it.
Path pathOfBlock(const CrossStreet& street, int block)
{
    auto z = street.z;

    if (block == thompsonColumn)
        return {street.westEnd,
                {-183.f, street.zNearThompson},
                {-161.8f, z},
                {westBroadwayX, z}};

    if (block < broadwayColumn)
        return {{avenueMiddles[block - 1], z}, {avenueMiddles[block], z}};

    auto shift = street.zPastBroadway - z;

    return {{broadwayX, z},
            {171.f, street.zAtDistrictEdge},
            {190.f, z + shift * 0.82f},
            {195.f, street.zPastBroadway},
            {218.f, street.zNearCrosby},
            street.eastEnd};
}

void addCrossStreet(SohoLanes& soho, int index)
{
    constexpr auto numBlocks = numAvenues - 1;

    auto& street = crossStreets[index];
    auto step = street.isEastbound ? 1 : -1;
    auto firstBlock = street.isEastbound ? 0 : numBlocks - 1;
    auto lastBlock = numBlocks - 1 - firstBlock;

    for (auto block = 0; block < numBlocks; ++block)
    {
        auto id = street.firstId + block;
        auto path = pathOfBlock(street, block);

        if (!street.isEastbound)
            std::ranges::reverse(path);

        auto& lane =
            soho.lanes.create(laneFrom(id,
                                       block == lastBlock ? street.exit : id + step,
                                       street.speed,
                                       std::move(path)));

        auto columnAhead = street.isEastbound ? block + 1 : block;
        lane.isCrosstown = true;
        setSignal(lane, nodeAt(index, columnAhead), stopDistanceBefore(columnAhead));
    }

    soho.entries[street.entry] = street.firstId + firstBlock;
}

void addAvenue(SohoLanes& soho, const Avenue& avenue)
{
    constexpr auto numStreets = (int) crossStreets.size();
    auto id = avenue.firstId;
    auto path = avenue.lead;

    for (auto count = 0; count < numStreets; ++count)
    {
        auto street = avenue.isSouthbound ? count : numStreets - 1 - count;
        auto end = PointXZ {avenue.x, crossStreets[street].z};
        path.add(end);

        auto& lane = soho.lanes.create(laneFrom(id, id + 1, avenue.speed, path));
        setSignal(lane,
                  nodeAt(street, avenue.column),
                  street == broomeStreetIndex ? 11.327f : 10.327f);

        path = {end};
        ++id;
    }

    soho.lanes.add(laneFrom(id, avenue.exit, avenue.speed, avenue.tail));
    soho.entries[avenue.entry] = avenue.firstId;
}

// From West Broadway's right side over Broome Street and into Watts Street.
Path pathIntoWattsStreet(PointXZ start)
{
    constexpr auto numSteps = 14;
    auto path = Path {};

    for (auto step = 0; step <= numSteps; ++step)
    {
        auto a = (float) step / numSteps;
        auto b = 1.f - a;

        path.add({start.x - 15.f * b * a * a - 10.6f * a * a * a,
                  start.z * b * b * b + 16.878f * a * b * b + 33.15f * b * a * a
                      + 13.55f * a * a * a});
    }

    for (auto point: Path {{-166.f, 15.28f},
                           {-172.f, 17.74f},
                           {-176.f, 19.52f},
                           {-190.f, 24.26f},
                           {-206.f, 30.47f},
                           {-218.f, 35.23f},
                           {-223.9f, 38.19f}})
        path.add(point);

    return path;
}

// Everyone turns into Watts Street. Those who go on to Canal Street in the original
// would have to join its traffic.
void addSouthboundWestBroadway(SohoLanes& soho)
{
    constexpr auto x = -151.6f;
    constexpr auto wattsLane = 93205;
    constexpr auto wattsNode = 158;
    constexpr auto wattsExit = 5733;
    constexpr auto beforeBroome = PointXZ {x, -0.64f};

    auto prince = PointXZ {x, crossStreets[0].z};
    auto spring = PointXZ {x, crossStreets[1].z};

    auto& toPrince = soho.lanes.create(
        laneFrom(93200, 93201, 7.5f, {{-154.54f, -387.5f}, {x, -334.f}, prince}));
    setSignal(toPrince, nodeAt(0, westBroadwayColumn), 10.327f);

    auto& toSpring =
        soho.lanes.create(laneFrom(93201, 93202, 7.5f, {prince, spring}));
    setSignal(toSpring, nodeAt(1, westBroadwayColumn), 10.327f);

    auto& toBroome =
        soho.lanes.create(laneFrom(93202, wattsLane, 7.5f, {spring, beforeBroome}));
    setSignal(toBroome, nodeAt(broomeStreetIndex, westBroadwayColumn), 0.687f);

    auto& watts = soho.lanes.create(
        laneFrom(wattsLane, wattsExit, 7.6f, pathIntoWattsStreet(beforeBroome)));
    setSignal(watts, wattsNode, 12.12f);

    soho.entries[448] = 93200;
}

TileKey tileAt(PointXZ point)
{
    constexpr auto size = (float) TileKey::sizeInMetres;
    return {(int) std::floor(point.x / size), (int) std::floor(point.z / size)};
}
} // namespace

SohoLanes SohoLanes::create()
{
    auto soho = SohoLanes {};

    for (auto street = 0; street < (int) crossStreets.size(); ++street)
        addCrossStreet(soho, street);

    for (auto& avenue: throughAvenues())
        addAvenue(soho, avenue);

    addSouthboundWestBroadway(soho);
    return soho;
}

eacp::Vector<Tile> laneTilesWithSoho(const eacp::Vector<Tile>& tiles)
{
    auto soho = SohoLanes::create();
    auto lanesByTile = std::map<TileKey, eacp::Vector<TrafficLane>> {};

    for (auto& tile: tiles)
    {
        auto& lanes = lanesByTile[tile.key];

        for (auto& lane: tile.trafficLanes)
        {
            auto entry = soho.entries.find(lane.id);
            auto& added = lanes.create(lane);

            if (entry != soho.entries.end())
                added.next = entry->second;
        }
    }

    for (auto& lane: soho.lanes)
        lanesByTile[tileAt(lane.path.front())].add(lane);

    auto result = eacp::Vector<Tile> {};

    for (auto& [key, lanes]: lanesByTile)
    {
        auto& tile = result.create();
        tile.key = key;
        tile.trafficLanes = std::move(lanes);
    }

    return result;
}
} // namespace blendiny::World
