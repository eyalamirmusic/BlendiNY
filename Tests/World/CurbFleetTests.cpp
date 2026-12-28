#include "Common.h"

#include <blendiny/World/Angles.h>
#include <blendiny/World/CurbFleet.h>
#include <blendiny/World/Gzip.h>
#include <blendiny/World/TileArchive.h>

#include <algorithm>
#include <array>
#include <limits>

using namespace nano;
using namespace blendiny;
using namespace blendiny::World;

namespace CurbFleetTests
{
constexpr auto handMadeCurbs = std::array<std::uint8_t, 38> {
    'C',  'R',  'F',  '1', // Header
    0x07, 0x00, 0xcd, 0x14, 2, // Lane 7
    0xc8, 0x00, 0x9c, 0xff, 0x00, 0x40, 4,  38, // 2 m, -1 m, facing east
    0x00, 0x00, 0xe8, 0x03, 0x00, 0x00, 13, 0, // 0 m, 10 m, facing uptown
    0x02, 0x40, 0x00, 0x00, 1, // SoHo's lane 93002
    0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0,  39};

constexpr auto lane7Start = PointXZ {1.5f, -2.25f};

TrafficLane laneStartingAt(int id, PointXZ start)
{
    auto lane = TrafficLane {};
    lane.id = id;
    lane.path = {start, {start.x + 50.f, start.z}};
    return lane;
}

std::string errorFromCurbs(GameData::Bytes survey)
{
    return WorldTests::errorFrom([&] { CurbFleet::parse(survey); });
}

std::string errorAfterChanging(int offset, std::uint8_t value)
{
    auto survey = handMadeCurbs;
    survey[(std::size_t) offset] = value;
    return errorFromCurbs(survey);
}

bool pointsAlong(const ParkedCar& car, PointXZ direction)
{
    auto forward = localZAxis(car.yaw);
    return WorldTests::isNear(forward.x, direction.x)
           && WorldTests::isNear(forward.z, direction.z);
}

auto tPlaces = test("CurbFleet/placesCarsFromTheLanesStart") = []
{
    auto fleet = CurbFleet::parse(handMadeCurbs);
    auto cars = fleet.carsBeside(laneStartingAt(7, lane7Start));

    check(cars.size() == 2);
    check(cars[0].position == PointXZ {3.5f, -3.25f});
    check(pointsAlong(cars[0], {1.f, 0.f}));
    check(cars[0].shell == 4);
    check(cars[0].colour == 0xffb000);

    check(cars[1].position == PointXZ {1.5f, 7.75f});
    check(pointsAlong(cars[1], {0.f, -1.f}));
    check(cars[1].shell == 13);
    check(cars[1].colour == 0x12161d);
};

auto tSohoLanes = test("CurbFleet/sohoLanesHaveTheirOwnIds") = []
{
    auto fleet = CurbFleet::parse(handMadeCurbs);

    check((int) fleet.groups.size() == 2);
    check(fleet.groups.at(93002).cars.size() == 1);
    check(fleet.groups.at(93002).cars[0].colour == 0x202d3b);
};

auto tOtherLanes = test("CurbFleet/unknownAndChangedLanesHaveNoCars") = []
{
    auto fleet = CurbFleet::parse(handMadeCurbs);

    check(fleet.carsBeside(laneStartingAt(8, lane7Start)).empty());
    check(fleet.carsBeside(laneStartingAt(7, {1.5f, -2.26f})).empty());
    check(fleet.carsBeside(TrafficLane {.id = 7}).empty());
};

auto tTruncated = test("CurbFleet/aTruncatedSurveyIsAnError") = []
{
    auto* data = handMadeCurbs.data();

    check(errorFromCurbs({data, 3}) == "curb-fleet.bin: does not start with CRF1");
    check(errorFromCurbs({data, 8})
          == "curb-fleet.bin: ends inside a group's header");
    check(errorFromCurbs({data, 24})
          == "curb-fleet.bin: ends inside the cars of lane 7");

    constexpr auto afterMagic = 4;
    constexpr auto afterLane7 = 25;

    for (auto size = 0; size < (int) handMadeCurbs.size(); ++size)
    {
        auto isWhole = size == afterMagic || size == afterLane7;
        check(errorFromCurbs({data, size}).empty() == isWhole);
    }
};

auto tTruncatedFile = test("CurbFleet/aTruncatedFileIsAnError") = []
{
    auto file = GameData::get("data/curb-fleet.bin");

    for (auto size: {0, 17, file.size() / 2, file.size() - 1})
        check(!WorldTests::errorFrom([&] { inflateGzip({file.data(), size}); })
                   .empty());
};

auto tMalformed = test("CurbFleet/malformedGroupsAreErrors") = []
{
    check(errorAfterChanging(0, 'X') == "curb-fleet.bin: does not start with CRF1");
    check(errorAfterChanging(4, 0) == "curb-fleet.bin: invalid group for lane 0");
    check(errorAfterChanging(8, 0) == "curb-fleet.bin: invalid group for lane 7");
    check(errorAfterChanging(15, 14) == "curb-fleet.bin: unknown shell 14");
    check(errorAfterChanging(16, 40) == "curb-fleet.bin: unknown colour 40");

    constexpr auto codeAfterSohos = std::uint8_t {0x44};
    check(errorAfterChanging(26, codeAfterSohos)
          == "curb-fleet.bin: invalid group for lane 94026");

    auto repeated = handMadeCurbs;
    repeated[25] = 7;
    repeated[26] = 0;
    check(errorFromCurbs(repeated) == "curb-fleet.bin: invalid group for lane 7");
};

struct LaneOffset
{
    float distance = std::numeric_limits<float>::max();

    // The cosine of the angle between the car's front and the lane's direction.
    float alignment = 1.f;
};

LaneOffset offsetFromLeg(const ParkedCar& car, PointXZ from, PointXZ to)
{
    auto leg = PointXZ {to.x - from.x, to.z - from.z};
    auto length = std::hypot(leg.x, leg.z);

    if (length == 0.f)
        return {};

    auto direction = PointXZ {leg.x / length, leg.z / length};
    auto dx = car.position.x - from.x;
    auto dz = car.position.z - from.z;
    auto along = std::clamp(dx * direction.x + dz * direction.z, 0.f, length);
    auto forward = localZAxis(car.yaw);

    return {std::hypot(dx - along * direction.x, dz - along * direction.z),
            forward.x * direction.x + forward.z * direction.z};
}

LaneOffset offsetFromLane(const ParkedCar& car, const TrafficLane& lane)
{
    auto nearest = LaneOffset {};

    for (auto index = 1; index < lane.path.size(); ++index)
    {
        auto offset = offsetFromLeg(car, lane.path[index - 1], lane.path[index]);

        if (offset.distance < nearest.distance)
            nearest = offset;
    }

    return nearest;
}

auto tEmbedded = test("CurbFleet/everyEmbeddedCarIsBesideItsLane") = []
{
    auto fleet = CurbFleet::embedded();
    auto numArchiveCars = 0;
    auto numSohoCars = 0;

    for (auto& [lane, group]: fleet.groups)
    {
        auto isSoho = lane >= CurbFleet::firstSohoLane;
        (isSoho ? numSohoCars : numArchiveCars) += group.cars.size();
    }

    check((int) fleet.groups.size() == 6469);
    check(numArchiveCars == 34995);
    check(numSohoCars == 286);

    auto numPlaced = 0;
    auto nearest = std::numeric_limits<float>::max();
    auto furthest = 0.f;
    auto worstAlignment = 1.f;

    for (auto& tile: TileArchive::embedded().loadAll())
    {
        for (auto& lane: tile.trafficLanes)
        {
            for (auto& car: fleet.carsBeside(lane))
            {
                auto offset = offsetFromLane(car, lane);
                ++numPlaced;
                nearest = std::min(nearest, offset.distance);
                furthest = std::max(furthest, offset.distance);
                worstAlignment = std::min(worstAlignment, offset.alignment);
            }
        }
    }

    constexpr auto cosineOfEightDegrees = 0.9903f;

    check(numPlaced == numArchiveCars);
    check(nearest > 1.4f);
    check(furthest < 10.5f);
    check(worstAlignment > cosineOfEightDegrees);
};
} // namespace CurbFleetTests
