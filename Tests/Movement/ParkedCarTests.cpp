#include <blendiny/Movement/Footprints.h>
#include <blendiny/Movement/GroundLevels.h>
#include <blendiny/Traffic/VehicleKind.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/CurbFleet.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace ParkedCarTests
{
using namespace blendiny;
using World::PointXZ;

static_assert(World::CurbFleet::numShells <= Traffic::numVehicleShells);

constexpr auto longestBody = 7.31f;

struct Body
{
    float reachAlong(PointXZ axis) const
    {
        return std::abs(forward.x * axis.x + forward.z * axis.z) * halfLength
               + std::abs(side.x * axis.x + side.z * axis.z) * halfWidth;
    }

    PointXZ at(float alongForward, float alongSide) const
    {
        auto length = alongForward * halfLength;
        auto width = alongSide * halfWidth;

        return {centre.x + forward.x * length + side.x * width,
                centre.z + forward.z * length + side.z * width};
    }

    PointXZ centre;
    PointXZ forward;
    PointXZ side;
    float halfLength = 0.f;
    float halfWidth = 0.f;
};

Body bodyOf(PointXZ position, float yaw, Traffic::VehicleSize size)
{
    return {position,
            World::localZAxis(yaw),
            World::localXAxis(yaw),
            size.length / 2.f,
            size.width / 2.f};
}

// How far one must move to clear the other: zero or less when they are apart.
float overlapDepth(const Body& a, const Body& b)
{
    auto depth = longestBody;
    auto between = PointXZ {b.centre.x - a.centre.x, b.centre.z - a.centre.z};

    for (auto axis: {a.forward, a.side, b.forward, b.side})
    {
        auto distance = std::abs(between.x * axis.x + between.z * axis.z);
        depth = std::min(depth, a.reachAlong(axis) + b.reachAlong(axis) - distance);
    }

    return depth;
}

// Looks at the car's edges every eighth of its length and width.
bool touchesBuilding(const Body& body, const Movement::Footprints& footprints)
{
    constexpr auto steps = 8;

    for (auto step = 0; step <= steps; ++step)
    {
        auto along = 2.f * (float) step / (float) steps - 1.f;

        for (auto edge: {-1.f, 1.f})
            if (footprints.contains(body.at(along, edge))
                || footprints.contains(body.at(edge, along)))
                return true;
    }

    return footprints.contains(body.centre);
}

bool standsOnRoad(const Body& body, const Movement::GroundLevels& ground)
{
    for (auto alongForward: {-1.f, 0.f, 1.f})
    {
        for (auto alongSide: {-1.f, 0.f, 1.f})
        {
            auto below = ground.levelAt(body.at(alongForward, alongSide));

            if (!below || below->surface != (int) World::Surface::Asphalt)
                return false;
        }
    }

    return true;
}

bool isFurtherWest(const Body& a, const Body& b)
{
    return a.centre.x < b.centre.x;
}

// `others` must be sorted from west to east.
template <typename Visitor>
void forEachNear(const Body& body, const eacp::Vector<Body>& others, Visitor&& visit)
{
    constexpr auto reach = longestBody + 1.f;
    auto west = Body {.centre = {body.centre.x - reach, 0.f}};
    auto first = std::lower_bound(others.begin(), others.end(), west, isFurtherWest);

    for (auto other = first; other != others.end(); ++other)
    {
        if (other->centre.x > body.centre.x + reach)
            return;

        if (std::abs(other->centre.z - body.centre.z) <= reach)
            visit(*other);
    }
}

eacp::Vector<World::Building> sohoBuildings()
{
    auto buildings = eacp::Vector<World::Building> {};

    for (auto& [bin, outline]: World::CityPlan::embedded().sohoFootprints)
        buildings.add(World::Building {.bin = bin, .outline = outline});

    return buildings;
}

auto tOverlaps = test("ParkedCars/curbCarsStandOnRoadsAndRarelyMeetAnything") = []
{
    auto typicalStallCar = Traffic::sizeOf(Traffic::VehicleShell::Saloon);
    auto fleet = World::CurbFleet::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();
    auto untiledBuildings = sohoBuildings();
    auto footprints = Movement::Footprints {tiles, untiledBuildings};
    auto ground = Movement::GroundLevels {tiles};
    auto cars = eacp::Vector<Body> {};
    auto stallCars = eacp::Vector<Body> {};

    for (auto& tile: tiles)
    {
        for (auto& lane: tile.trafficLanes)
        {
            for (auto& car: fleet.carsBeside(lane))
                cars.add(bodyOf(car.position,
                                car.yaw,
                                Traffic::sizeOf((Traffic::VehicleShell) car.shell)));

            for (auto& stall: lane.stalls)
                stallCars.add(bodyOf(stall.position, stall.yaw, typicalStallCar));
        }
    }

    std::sort(cars.begin(), cars.end(), isFurtherWest);
    std::sort(stallCars.begin(), stallCars.end(), isFurtherWest);

    auto numOffTheRoad = 0;
    auto numCentresInside = 0;
    auto numTouchingBuildings = 0;
    auto numMeetingEachOther = 0;
    auto numMeetingStallCars = 0;

    for (auto& car: cars)
    {
        numOffTheRoad += !standsOnRoad(car, ground);
        numCentresInside += footprints.contains(car.centre);
        numTouchingBuildings += touchesBuilding(car, footprints);

        forEachNear(car,
                    cars,
                    [&](const Body& other)
                    {
                        if (&car < &other)
                            numMeetingEachOther += overlapDepth(car, other) > 0.f;
                    });
        forEachNear(car,
                    stallCars,
                    [&](const Body& stall)
                    { numMeetingStallCars += overlapDepth(car, stall) > 0.f; });
    }

    check(cars.size() == 34995);
    check(numOffTheRoad == 0);
    check(numCentresInside == 22);
    check(numTouchingBuildings == 27);
    check(numMeetingEachOther == 0);
    check(numMeetingStallCars == 22);
};
} // namespace ParkedCarTests
