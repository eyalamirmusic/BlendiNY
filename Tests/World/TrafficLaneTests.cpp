#include "Common.h"

#include <blendiny/World/Angles.h>
#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace TrafficLaneTests
{
Tile tileWithLane(const std::string& row)
{
    return parseTile({3, -4}, R"({"d":{"v":[)" + row + "]}}");
}

TrafficLane laneFrom(const std::string& row)
{
    return tileWithLane(row).trafficLanes[0];
}

std::string errorFromLane(const std::string& row)
{
    return WorldTests::errorFrom([&] { tileWithLane(row); });
}

bool isNearPoint(PointXZ point, PointXZ expected)
{
    return WorldTests::isNear(point.x, expected.x)
           && WorldTests::isNear(point.z, expected.z);
}

auto tFields = test("TrafficLanes/decodesARow") = []
{
    auto lane = laneFrom("[-692.9,327.1,637,10590,2,128,78,[-100,-200,-308,-667],"
                         "[-50,-186,0],737]");

    check(lane.id == 637);
    check(lane.next == 10590);
    check(lane.node == 737);
    check(!lane.isCrosstown);
    check(lane.hasSignal);
    check(lane.stopDistance == 12.8f);
    check(lane.speed == 7.8f);

    check(lane.path.size() == 3);
    check(lane.path[0] == PointXZ {-692.9f, 327.1f});
    check(isNearPoint(lane.path[1], {-702.9f, 307.1f}));
    check(isNearPoint(lane.path[2], {-723.7f, 260.4f}));

    check(lane.stalls.size() == 1);
    check(isNearPoint(lane.stalls[0].position, {-697.9f, 308.5f}));
};

auto tOptional = test("TrafficLanes/zeroMeansNoNextLaneAndNoIntersection") = []
{
    auto lane = laneFrom("[0,0,1,0,1,0,78,[10,0],[],0]");

    check(!lane.next);
    check(!lane.node);
    check(lane.isCrosstown);
    check(!lane.hasSignal);
    check(lane.stalls.empty());
};

auto tStallYaws = test("TrafficLanes/stallBearingsBecomeYaws") = []
{
    auto lane = laneFrom("[0,0,1,0,0,0,78,[10,0],[0,0,0,0,0,1571],0]");

    check(isNearPoint(localZAxis(lane.stalls[0].yaw), {0.f, -1.f}));
    check(isNearPoint(localZAxis(lane.stalls[1].yaw), {1.f, 0.f}));
};

auto tMalformed = test("TrafficLanes/malformedRowsAreErrors") = []
{
    constexpr auto prefix = "tile 3_-4: traffic lane 0: ";
    auto withPrefix = [](const std::string& text) { return prefix + text; };

    check(errorFromLane("[0,0,1,0,0,0,78,[10,0],[]]")
          == withPrefix("a traffic lane row has 9 elements instead of 10"));
    check(errorFromLane("[0,0,0,0,0,0,78,[10,0],[],0]")
          == withPrefix("lane id 0 is not above zero"));
    check(errorFromLane("[0,0,1,0,4,0,78,[10,0],[],0]")
          == withPrefix("unknown lane flags 4"));
    check(errorFromLane("[0,0,1,0,0,0,78,[],[],0]")
          == withPrefix("a lane path has 0 coordinates"));
    check(errorFromLane("[0,0,1,0,0,0,78,[10,0,5],[],0]")
          == withPrefix("a lane path has 3 coordinates"));
    check(errorFromLane("[0,0,1,0,0,0,78,[10,0],[1,2],0]")
          == withPrefix("a stall list ends inside a stall"));
};
} // namespace TrafficLaneTests
