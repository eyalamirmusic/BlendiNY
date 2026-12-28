// Ported from Manhattan's districts/sohoTraffic.js, Copyright (c) 2026 Blendi, under
// the MIT License. See THIRD_PARTY.md.

#include "SohoLanes.h"

#include "SohoStalls.h"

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

TrafficLane laneFrom(int id, std::optional<int> next, float speed, Path path)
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

namespace WestBroadway
{
constexpr auto laneToBroome = 93202;
constexpr auto laneToGrand = 93203;
constexpr auto laneToCanal = 93204;

// From where the turn into Canal Street starts.
Path turnIntoCanalStreet()
{
    return {{-158.28f, 255.42f},
            {-158.64f, 257.48f},
            {-159.37f, 259.44f},
            {-160.64f, 261.21f},
            {-162.24f, 262.56f},
            {-164.2f, 263.51f},
            {-166.23f, 263.89f},
            {-168.39076f, 263.48962f}};
}
} // namespace WestBroadway

float lengthOf(const Path& path)
{
    auto length = 0.f;

    for (auto index = 1; index < path.size(); ++index)
        length += std::hypot(path[index].x - path[index - 1].x,
                             path[index].z - path[index - 1].z);

    return length;
}

// Forks before Broome Street: into Watts Street, and on to Canal Street.
void addSouthboundWestBroadway(SohoLanes& soho)
{
    using namespace WestBroadway;

    constexpr auto x = -151.6f;
    constexpr auto wattsLane = 93205;
    constexpr auto wattsNode = 158;
    constexpr auto wattsExit = 5733;
    constexpr auto canalNode = 2598;
    constexpr auto metresFromLineToEndOfTurn = 21.4f;
    constexpr auto beforeBroome = PointXZ {x, -0.64f};

    auto prince = PointXZ {x, crossStreets[0].z};
    auto spring = PointXZ {x, crossStreets[1].z};

    auto& toPrince = soho.lanes.create(
        laneFrom(93200, 93201, 7.5f, {{-154.54f, -387.5f}, {x, -334.f}, prince}));
    setSignal(toPrince, nodeAt(0, westBroadwayColumn), 10.327f);

    auto& toSpring =
        soho.lanes.create(laneFrom(93201, 93202, 7.5f, {prince, spring}));
    setSignal(toSpring, nodeAt(1, westBroadwayColumn), 10.327f);

    auto& toBroome = soho.lanes.create(
        laneFrom(laneToBroome, wattsLane, 7.5f, {spring, beforeBroome}));
    setSignal(toBroome, nodeAt(broomeStreetIndex, westBroadwayColumn), 0.687f);

    auto grand = PointXZ {x, crossStreets[3].z};
    auto& toGrand = soho.lanes.create(
        laneFrom(laneToGrand, laneToCanal, 7.5f, {beforeBroome, grand}));
    setSignal(toGrand, nodeAt(3, westBroadwayColumn), 10.327f);

    auto turn = turnIntoCanalStreet();
    auto& toCanal = soho.lanes.create(laneFrom(
        laneToCanal, {}, 7.5f, {grand, {x, 144.f}, {-154.73f, 185.f}, turn[0]}));
    setSignal(toCanal, canalNode, metresFromLineToEndOfTurn - lengthOf(turn));

    auto& watts = soho.lanes.create(
        laneFrom(wattsLane, wattsExit, 7.6f, pathIntoWattsStreet(beforeBroome)));
    setSignal(watts, wattsNode, 12.12f);

    soho.entries[448] = 93200;
}

const TrafficLane* findLane(const eacp::Vector<Tile>& tiles, int id)
{
    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            if (lane.id == id)
                return &lane;

    return nullptr;
}

LaneRule& ruleOf(AvenueLanes& lanes, int lane)
{
    auto found = std::ranges::find(lanes.rules, lane, &LaneRule::lane);

    if (found != lanes.rules.end())
        return *found;

    auto& rule = lanes.rules.create();
    rule.lane = lane;
    return rule;
}

void replacePath(AvenueLanes& lanes, int lane, Path path)
{
    auto& rule = ruleOf(lanes, lane);
    rule.isStraightened = false;
    rule.path = std::move(path);
}

void addWestBroadwayFork(AvenueLanes& lanes)
{
    using namespace WestBroadway;

    lanes.forks.add({.lane = laneToBroome, .next = laneToGrand});
    lanes.corners.add({.lane = laneToCanal,
                       .side = TurnSide::Right,
                       .next = 15918,
                       .entryDistance = 11.9f,
                       .path = turnIntoCanalStreet()});
}

namespace Broadway
{
constexpr auto laneToHouston = 5078;
constexpr auto laneOverHouston = 6771;
constexpr auto lanePastHouston = 3434;
constexpr auto firstLaneInSoho = 93800;

constexpr auto westSlot = 1;
constexpr auto eastSlot = 2;
constexpr auto westX = 158.415f;
constexpr auto eastX = 164.755f;

// Follows Broadway's lanes from Houston Street on.
class SideLane
{
public:
    SideLane(AvenueLanes& lanesToExtend, int slotToUse)
        : lanes(lanesToExtend)
        , slot(slotToUse)
    {
    }

    int firstId() const { return ExtraLane::idFor(laneToHouston, slot); }

    void add(int mainLane, Path path)
    {
        auto extra = ExtraLane {};
        extra.mainLane = mainLane;
        extra.slot = slot;
        extra.path = std::move(path);

        if (previous >= 0)
            lanes.extraLanes[previous].next = extra.id();

        previous = lanes.extraLanes.size();
        lanes.extraLanes.add(extra);
    }

    // Through SoHo, up to its last cross street.
    void addAlong(float x, Path lead)
    {
        auto id = firstLaneInSoho;

        for (auto& street: crossStreets)
        {
            lead.add({x, street.z});
            add(id++, lead);
            lead = {{x, street.z}};
        }
    }

    void leadTo(int next) { lanes.extraLanes[previous].next = next; }
    int lastId() const { return lanes.extraLanes[previous].id(); }

private:
    AvenueLanes& lanes;
    int slot = 0;
    int previous = -1;
};

LaneCorner turnIntoGrandStreet(int lane)
{
    constexpr auto radius = 8.06f;
    constexpr auto numSteps = 11;
    constexpr auto quarterTurn = 1.5707964f;

    // Grand Street's lane bends towards its south kerb there.
    auto grand = pathOfBlock(crossStreets[3], broadwayColumn);
    auto share = (eastX + radius - grand[1].x) / (grand[2].x - grand[1].x);
    auto end = std::lerp(grand[1].z, grand[2].z, share);
    auto entry = lengthOf({grand[0], grand[1], {eastX + radius, end}});
    auto path = Path {{eastX, end - radius}};

    for (auto step = 1; step <= numSteps; ++step)
    {
        auto angle = (float) step * quarterTurn / numSteps;
        path.add({eastX + radius * (1.f - std::cos(angle)),
                  end - radius + radius * std::sin(angle)});
    }

    return {.lane = lane,
            .side = TurnSide::Left,
            .next = crossStreets[3].firstId + numAvenues - 2,
            .entryDistance = entry,
            .path = std::move(path)};
}
} // namespace Broadway

void addBroadwaySideLanes(AvenueLanes& lanes)
{
    using namespace Broadway;

    constexpr auto laneBeforeHouston = 5077;
    constexpr auto laneAfterSoho = 6151;
    constexpr auto lastLaneInSoho = firstLaneInSoho + (int) crossStreets.size();

    // The tiles' own lane moves to the middle.
    replacePath(lanes,
                laneToHouston,
                {{160.58f, -545.49f}, {161.27f, -491.f}, {161.27f, -478.09f}});
    replacePath(lanes, laneOverHouston, {{161.27f, -478.09f}, {161.27f, -459.08f}});
    replacePath(lanes, lanePastHouston, {{161.27f, -459.08f}, {161.32f, -385.28f}});

    auto west = SideLane {lanes, westSlot};

    for (auto& extra: lanes.extraLanes)
        if (extra.mainLane == laneBeforeHouston && extra.slot == westSlot)
            extra.next = west.firstId();

    west.add(laneToHouston,
             {{157.46f, -545.48f}, {158.1f, -491.f}, {158.1f, -478.09f}});
    west.add(laneOverHouston, {{158.1f, -478.09f}, {158.1f, -459.08f}});
    west.add(lanePastHouston, {{158.1f, -459.08f}, {158.19f, -385.28f}});
    west.addAlong(westX,
                  {{158.19f, -385.28f}, {158.63f, -349.f}, {158.63f, -328.f}});
    west.add(
        lastLaneInSoho,
        {{westX, 135.f}, {158.11f, 145.f}, {157.14f, 166.f}, {156.08f, 196.6f}});
    west.leadTo(ExtraLane::idFor(laneAfterSoho, westSlot));

    auto east = SideLane {lanes, eastSlot};
    east.add(laneToHouston,
             {{163.905f, -541.8f}, {164.41f, -491.f}, {164.41f, -478.09f}});
    east.add(laneOverHouston, {{164.41f, -478.09f}, {164.41f, -459.08f}});
    east.add(lanePastHouston, {{164.41f, -459.08f}, {164.46f, -385.28f}});
    east.addAlong(eastX,
                  {{164.46f, -385.28f}, {164.97f, -349.f}, {164.97f, -328.f}});
    lanes.corners.add(turnIntoGrandStreet(east.lastId()));
}

// Traffic along Canal Street moves over to a second lane, and leaves the first to
// those who turn into the street.
struct SecondCanalLane
{
    static constexpr auto slot = 0;

    PointXZ beside(PointXZ point) const
    {
        return {point.x + shift.x, point.z + shift.z};
    }

    // From the lane before it, halfway along.
    Path pathOver(const TrafficLane& before, PointXZ mainStart) const
    {
        constexpr auto numSteps = 8;
        auto start = before.path.front();
        auto end = before.path.back();
        auto path = Path {start};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto share = (float) step / numSteps;
            auto moved = share * share * (3.f - 2.f * share);
            auto along = 0.15f + 0.61f * share;

            path.add({start.x + (end.x - start.x) * along + shift.x * moved,
                      start.z + (end.z - start.z) * along + shift.z * moved});
        }

        path.add(beside(mainStart));
        return path;
    }

    int laneBefore = 0;
    eacp::Vector<int> mainLanes;
    PointXZ shift;
};

void add(AvenueLanes& lanes,
         const SecondCanalLane& second,
         const eacp::Vector<Tile>& tiles)
{
    auto* before = findLane(tiles, second.laneBefore);
    auto* first = findLane(tiles, second.mainLanes.front());

    if (before == nullptr || first == nullptr)
        return;

    replacePath(lanes, before->id, second.pathOver(*before, first->path.front()));
    ruleOf(lanes, before->id).next =
        ExtraLane::idFor(first->id, SecondCanalLane::slot);

    for (auto index = 0; index < second.mainLanes.size(); ++index)
    {
        auto* main = findLane(tiles, second.mainLanes[index]);

        if (main == nullptr)
            return;

        auto extra = ExtraLane {};
        extra.mainLane = main->id;
        extra.slot = SecondCanalLane::slot;
        extra.path = {second.beside(main->path.front()),
                      second.beside(main->path.back())};

        if (index + 1 < second.mainLanes.size())
            extra.next =
                ExtraLane::idFor(second.mainLanes[index + 1], SecondCanalLane::slot);

        lanes.extraLanes.add(extra);
    }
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
    addSohoStalls(soho.lanes);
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

AvenueLanes avenueLanesWithSoho(AvenueLanes lanes, const eacp::Vector<Tile>& tiles)
{
    addWestBroadwayFork(lanes);
    addBroadwaySideLanes(lanes);

    add(lanes,
        {.laneBefore = 1269,
         .mainLanes = {4596, 10622, 4929, 10893, 3307},
         .shift = {0.56f, -3.03f}},
        tiles);
    add(lanes,
        {.laneBefore = 3476,
         .mainLanes = {15918, 1065, 9754, 9755, 11125},
         .shift = {-0.56f, 3.03f}},
        tiles);

    return lanes;
}

bool isOnBroadwaysAddedLane(int laneBeside, PointXZ position)
{
    return (laneBeside == Broadway::laneToHouston
            || laneBeside == Broadway::lanePastHouston)
           && position.x > 163.f && position.x < 167.f && position.z > -545.f
           && position.z < -385.f;
}
} // namespace blendiny::World
