#include "Common.h"

#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <map>

using namespace nano;
using namespace blendiny;

namespace AvenueLanesTests
{
using World::PointXZ;

constexpr auto laneStart = PointXZ {-10.5f, 20.f};
constexpr auto laneCheck = "28686";

// Lane 7, from (-10.5, 20) to (-10.5, 120).
eacp::Vector<World::Tile> oneLane()
{
    auto lane = World::TrafficLane {};
    lane.id = 7;
    lane.path = {laneStart, {-10.5f, 120.f}};

    auto tile = World::Tile {};
    tile.trafficLanes.add(lane);
    return {tile};
}

struct FileText
{
    std::string text() const
    {
        return R"({"links":[)" + links + R"(],"corners":[)" + corners
               + R"(],"rules":[)" + rules + R"(],"parkways":[)" + parkways
               + R"(],"stands":[[1]]})";
    }

    std::string links;
    std::string corners;
    std::string rules;
    std::string parkways;
};

World::AvenueLanes lanesFrom(const FileText& file)
{
    return World::parseAvenueLanes(file.text(), oneLane());
}

std::string errorFromFile(const FileText& file)
{
    return WorldTests::errorFrom([&] { lanesFrom(file); });
}

std::string rowOf(const std::string& rest, const std::string& check = laneCheck)
{
    return "[7," + check + "," + rest + "]";
}

bool isNearPlace(PointXZ point, PointXZ expected, float tolerance = 0.001f)
{
    return WorldTests::isNear(point.x, expected.x, tolerance)
           && WorldTests::isNear(point.z, expected.z, tolerance);
}

auto tExtraLane = test("AvenueLanes/extraLanesStartFromTheMainLane") = []
{
    auto lanes = lanesFrom({.links = rowOf("2,-65557,0,-300,50,-310,9000") + ","
                                     + rowOf("5,0,-5121,1,2,3,4,5,6")});
    check(lanes.extraLanes.size() == 2);

    auto& first = lanes.extraLanes[0];
    check(first.mainLane == 7);
    check(first.slot == 2);
    check(first.id() == -131079);
    check(first.next == -65557);
    check(!first.continuedLane);
    check(!first.isForBuses());
    check(first.path.size() == 2);
    check(isNearPlace(first.path[0], {-13.5f, 20.5f}));
    check(isNearPlace(first.path[1], {-13.6f, 110.f}));

    auto& second = lanes.extraLanes[1];
    check(!second.next);
    check(second.continuedLane == -5121);
    check(second.isForBuses());
    check(second.path.size() == 3);
};

auto tCorner = test("AvenueLanes/cornersStartFromTheLanesEnd") = []
{
    auto lanes = lanesFrom({.corners = rowOf("12277,1160,1,0,-1500,100,-700") + ","
                                       + rowOf("12277,1160,-1,0,-1500,100,-700")});
    check(lanes.corners.size() == 2);

    auto& corner = lanes.corners[0];
    check(corner.lane == 7);
    check(corner.next == 12277);
    check(corner.entryDistance == 11.6f);
    check(corner.side == World::TurnSide::Right);
    check(corner.path.size() == 2);
    check(isNearPlace(corner.path[0], {-10.5f, 105.f}));
    check(isNearPlace(corner.path[1], {-9.5f, 113.f}));
    check(lanes.corners[1].side == World::TurnSide::Left);
};

auto tRule = test("AvenueLanes/rulesChangeOnlyWhatTheyName") = []
{
    auto lanes =
        lanesFrom({.rules = rowOf("1,0,0,0,0") + "," + rowOf("0,-11360,129,4192,5,1")
                            + "," + rowOf("0,0,0,0,-1")});
    check(lanes.rules.size() == 3);

    auto& closure = lanes.rules[0];
    check(closure.lane == 7);
    check(closure.isClosed);
    check(!closure.isStraightened);
    check(!closure.end);
    check(!closure.next);
    check(!closure.removesStall(0));

    auto& correction = lanes.rules[1];
    check(!correction.isClosed);
    check(correction.isStraightened);
    check(correction.end == World::LaneEnd {-11360, 12.9f});
    check(correction.next == 4192);
    check(correction.removesStall(0));
    check(!correction.removesStall(1));
    check(correction.removesStall(2));

    check(lanes.rules[2].removesStall(0));
    check(lanes.rules[2].removesStall(31));
};

auto tWrongCheck = test("AvenueLanes/aWrongCheckDropsTheRow") = []
{
    auto lanes = lanesFrom({
        .links = rowOf("1,0,0,1,2,3,4", "28687") + "," + rowOf("2,0,0,1,2,3,4"),
        .corners = rowOf("1,2,1,0,0,1,1", "0"),
        .rules = rowOf("1,0,0,0,0", "28685"),
    });

    check(lanes.extraLanes.size() == 1);
    check(lanes.extraLanes[0].slot == 2);
    check(lanes.corners.empty());
    check(lanes.rules.empty());
    check(lanes.numDroppedRows == 3);
};

auto tUnknownLane = test("AvenueLanes/anUnknownLaneDropsTheRow") = []
{
    auto lanes = lanesFrom({.rules = "[8,28686,1,0,0,0,0]", .parkways = "8,7,8"});

    check(lanes.rules.empty());
    check(lanes.numDroppedRows == 1);
    check(lanes.parkways == std::set<int> {7, 8});
};

auto tFarLane = test("AvenueLanes/aLaneFarOutsideTheCityDropsItsRows") = []
{
    auto tiles = oneLane();
    tiles[0].trafficLanes[0].path[0] = {-1e38f, 1e38f};

    auto lanes = World::parseAvenueLanes(
        FileText {.rules = rowOf("1,0,0,0,0")}.text(), tiles);

    check(lanes.rules.empty());
    check(lanes.numDroppedRows == 1);
};

auto tMalformed = test("AvenueLanes/malformedRowsAreErrors") = []
{
    auto prefixed = [](const std::string& text)
    { return "avenue-lanes.bin: " + text; };

    check(errorFromFile({.links = "[7]"})
          == prefixed("links 0: the row has 1 elements, fewer than 2"));
    check(errorFromFile({.links = rowOf("1,0")})
          == prefixed("links 0: the row has 4 elements, fewer than 5"));
    check(errorFromFile({.links = rowOf("6,0,0,1,2,3,4")})
          == prefixed("links 0: unknown lane slot 6"));
    check(errorFromFile({.links = rowOf("1,0,0,1,2")})
          == prefixed("links 0: a lane path has 2 coordinates"));
    check(errorFromFile({.corners = rowOf("1,2,1,0,0,1,1,5")})
          == prefixed("corners 0: a lane path has 5 coordinates"));
    check(errorFromFile({.corners = rowOf("1,2,0,0,0,1,1")})
          == prefixed("corners 0: unknown turn side 0"));
    check(errorFromFile({.rules = rowOf("0,0,0,0")})
          == prefixed("rules 0: the row has 6 elements, fewer than 7"));
    check(errorFromFile({.rules = rowOf("2,0,0,0,0")})
          == prefixed("rules 0: 2 is not a flag"));
    check(WorldTests::errorFrom(
              [] { World::parseAvenueLanes(R"({"links":[]})", oneLane()); })
          == prefixed("there is no 'corners' member"));
};

auto tTruncated = test("AvenueLanes/aTruncatedFileIsAnError") = []
{
    auto file = GameData::get("data/avenue-lanes.bin");
    auto tiles = oneLane();

    auto errorAtLength = [&](int length)
    {
        return WorldTests::errorFrom(
            [&] { World::decodeAvenueLanes({file.data(), length}, tiles); });
    };

    for (auto length = 0; length < file.size(); length += 997)
        check(errorAtLength(length).starts_with("avenue-lanes.bin: "));

    check(errorAtLength(file.size() - 1).starts_with("avenue-lanes.bin: "));
};

using TileLanes = std::map<int, World::TrafficLane>;

TileLanes lanesOf(const eacp::Vector<World::Tile>& tiles)
{
    auto lanes = TileLanes {};

    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            lanes[lane.id] = lane;

    return lanes;
}

PointXZ pointAlong(const eacp::Vector<PointXZ>& path, float distance)
{
    for (auto index = 1; index < path.size(); ++index)
    {
        auto from = path[index - 1];
        auto to = path[index];
        auto length = std::hypot(to.x - from.x, to.z - from.z);

        if (distance <= length)
        {
            auto part = distance / length;
            return {from.x + (to.x - from.x) * part,
                    from.z + (to.z - from.z) * part};
        }

        distance -= length;
    }

    return path.back();
}

float distanceBetween(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

auto tEmbedded = test("AvenueLanes/everyEmbeddedRowMatchesItsLane") = []
{
    constexpr auto numUnderBridgePiers = 5;

    auto lanes =
        World::embeddedAvenueLanes(World::TileArchive::embedded().loadAll());

    check(lanes.numDroppedRows == 0);
    check(lanes.extraLanes.size() == 4020);
    check(lanes.corners.size() == 432);
    check(lanes.rules.size() == 1782 + numUnderBridgePiers);
    check((int) lanes.parkways.size() == 375);

    auto countRules = [&](auto&& matches)
    { return (int) std::ranges::count_if(lanes.rules, matches); };

    check(countRules([](auto& rule) { return rule.isClosed; })
          == 369 + numUnderBridgePiers);
    check(countRules([](auto& rule) { return rule.end.has_value(); }) == 26);
    check(countRules([](auto& rule) { return rule.next.has_value(); }) == 2);
    check(countRules([](auto& rule) { return rule.removedStalls != 0; }) == 66);
    check(countRules([](auto& rule) { return rule.isStraightened; }) == 1344);
};

auto tEmbeddedExtraLanes = test("AvenueLanes/embeddedExtraLanesFitTheCity") = []
{
    auto tiles = World::TileArchive::embedded().loadAll();
    auto lanes = World::embeddedAvenueLanes(tiles);
    auto tileLanes = lanesOf(tiles);

    auto slotCounts = std::map<int, int> {};
    auto ids = std::set<int> {};
    auto widestShift = 0.f;

    for (auto& extra: lanes.extraLanes)
    {
        ++slotCounts[extra.slot];
        ids.insert(extra.id());
        widestShift = std::max(
            widestShift,
            distanceBetween(extra.path[0], tileLanes[extra.mainLane].path[0]));
    }

    auto numWithoutNext = 0;
    auto unknownNexts = std::set<int> {};
    auto continuedLanes = std::set<int> {};

    for (auto& extra: lanes.extraLanes)
    {
        if (extra.continuedLane)
            continuedLanes.insert(*extra.continuedLane);

        if (!extra.next)
            ++numWithoutNext;
        else if (!ids.contains(*extra.next) && !tileLanes.contains(*extra.next))
            unknownNexts.insert(*extra.next);
    }

    check(
        slotCounts
        == std::map<int, int> {{1, 1955}, {2, 1321}, {3, 226}, {4, 198}, {5, 320}});
    check((int) ids.size() == 4020);
    check(widestShift < 10.f);
    check(numWithoutNext == 430);
    check(unknownNexts == std::set<int> {-15978});
    check(continuedLanes == std::set<int> {-7969, -5121});
    check(!ids.contains(-7969) && !ids.contains(-5121));

    for (auto id: lanes.parkways)
        check(tileLanes.contains(id));
};

auto tEmbeddedCorners = test("AvenueLanes/embeddedCornersJoinTheirLanes") = []
{
    auto tiles = World::TileArchive::embedded().loadAll();
    auto lanes = World::embeddedAvenueLanes(tiles);
    auto tileLanes = lanesOf(tiles);
    auto widestGap = 0.f;

    for (auto& rule: lanes.rules)
    {
        auto& path = tileLanes[rule.lane].path;

        if (rule.isStraightened)
            path = {PointXZ {path[0]}, PointXZ {path.back()}};
    }

    for (auto& corner: lanes.corners)
    {
        check(tileLanes.contains(corner.next));

        auto entry = pointAlong(tileLanes[corner.next].path, corner.entryDistance);
        widestGap = std::max(widestGap, distanceBetween(corner.path.back(), entry));
    }

    check(widestGap < 0.02f);
};
} // namespace AvenueLanesTests
