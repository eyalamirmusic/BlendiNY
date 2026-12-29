#include <blendiny/Movement/Boarding.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/PlanAxes.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;

namespace BoardingTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using World::PointXZ;
using World::Surface;
using World::TravelDirection;

using Buildings = eacp::Vector<World::Building>;
using Tiles = eacp::Vector<World::Tile>;

constexpr auto pi = std::numbers::pi;
constexpr auto uptown = 0.0;
constexpr auto downtown = pi;

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatX = 4000.f;

constexpr auto centreX = flatX + 80.f;
constexpr auto roadHalfWidth = 6.f;

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::GroundLayer band(Surface surface, float west, float east)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = rectangle({west, 0.f}, {east, 160.f});
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

// Runs uptown through the middle of the tile, between two pavements.
World::Tile streetTile(TravelDirection direction)
{
    constexpr auto west = 80.f - roadHalfWidth;
    constexpr auto east = 80.f + roadHalfWidth;

    auto street = World::StreetSegment {};
    street.start = {centreX, 155.f};
    street.end = {centreX, 5.f};
    street.halfWidth = roadHalfWidth;
    street.direction = direction;

    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = {band(Surface::Flags, 0.f, west),
                   band(Surface::Asphalt, west, east),
                   band(Surface::Flags, east, 160.f)};
    tile.streets = {street};
    return tile;
}

World::Building block(PointXZ lowest, PointXZ highest)
{
    auto building = World::Building {};
    building.outline = rectangle(lowest, highest);
    return building;
}

struct Street
{
    explicit Street(TravelDirection direction, const Buildings& buildings = {})
        : tiles {streetTile(direction)}
        , world {GroundLevels {tiles},
                 Footprints {{}, buildings},
                 World::Terrain::embedded()}
        , streets {tiles}
    {
    }

    std::optional<CarPose> carFor(PlanVector walker, double yaw) const
    {
        return streets.findPlaceForCar(world, walker, yaw);
    }

    Tiles tiles;
    CollisionWorld world;
    PickupStreets streets;
};

bool facesTowards(const CarPose& pose, double yaw)
{
    return std::cos(pose.yaw - yaw) > 0.9999;
}

double distanceBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

double distanceTo(const StandingPlace& place, const Car& car)
{
    return distanceBetween({place.position.x, place.position.z}, {car.x, car.z});
}

bool canStandAt(const CollisionWorld& world, PointXZ point)
{
    return world.canStand(point, world.floorHeight(point));
}

bool isPlaceToStand(const CollisionWorld& world, const StandingPlace& place)
{
    return place.floor == world.floorHeight(place.position)
           && world.canStand(place.position, place.floor);
}

bool isOnOpenRoad(const CollisionWorld& world, const CarPose& pose)
{
    return std::ranges::all_of(sampledPoints(pose),
                               [&](PlanVector sample)
                               {
                                   auto point = sample.rounded();
                                   return world.isRoad(point)
                                          && canStandAt(world, point);
                               });
}

bool allowsTravel(const World::StreetSegment& street, const CarPose& pose)
{
    auto x = (double) street.end.x - street.start.x;
    auto z = (double) street.end.z - street.start.z;
    auto length = std::hypot(x, z);

    if (length < 0.5)
        return false;

    x /= length;
    z /= length;

    auto fromStartX = pose.x - street.start.x;
    auto fromStartZ = pose.z - street.start.z;
    auto along = fromStartX * x + fromStartZ * z;
    auto across = std::abs(fromStartX * z - fromStartZ * x);

    if (along < -4.0 || along > length + 4.0 || across > street.halfWidth)
        return false;

    auto alignment = std::sin(pose.yaw) * x - std::cos(pose.yaw) * z;

    switch (street.direction)
    {
        case TravelDirection::StartToEnd:
            return alignment > 0.9999;
        case TravelDirection::EndToStart:
            return alignment < -0.9999;
        default:
            return std::abs(alignment) > 0.9999;
    }
}

struct City
{
    bool allowsTravelAt(const CarPose& pose) const
    {
        return std::ranges::any_of(tiles,
                                   [&](const World::Tile& tile)
                                   {
                                       return std::ranges::any_of(
                                           tile.streets,
                                           [&](const World::StreetSegment& street)
                                           { return allowsTravel(street, pose); });
                                   });
    }

    Tiles tiles = World::TileArchive::embedded().loadAll();
    CollisionWorld world =
        CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    PickupStreets streets {tiles};
};

const City& city()
{
    static const auto shared = City {};
    return shared;
}

CarPose checkedCarFromPavement(PlanVector walker, double yaw)
{
    auto point = walker.rounded();
    check(canStandAt(city().world, point) && !city().world.isRoad(point));

    auto pose = city().streets.findPlaceForCar(city().world, walker, yaw);
    check(pose.has_value());

    if (!pose)
        return {};

    check(isOnOpenRoad(city().world, *pose));
    check(canPlaceCar(city().world, *pose));
    check(city().allowsTravelAt(*pose));
    check(distanceBetween({pose->x, pose->z}, walker) < 30.0);
    return *pose;
}

Car parkedAt(const CarPose& pose)
{
    return {.x = pose.x, .z = pose.z, .yaw = pose.yaw};
}

auto tTwoWay =
    test("Boarding/aTwoWayStreetIsDrivenOnTheRightTheWayTheWalkerLooks") = []
{
    auto street = Street {TravelDirection::BothWays};

    for (auto pavement: {-9.0, 9.0})
    {
        auto walker = PlanVector {centreX + pavement, 80.0};
        auto up = street.carFor(walker, uptown + 0.4);
        auto down = street.carFor(walker, downtown + 0.4);

        check(up && facesTowards(*up, uptown) && up->x > centreX + 1.0);
        check(down && facesTowards(*down, downtown) && down->x < centreX - 1.0);
        check(up && isOnOpenRoad(street.world, *up));
        check(down && isOnOpenRoad(street.world, *down));
        check(up && std::abs(up->z - walker.z) < 0.001);
    }
};

auto tOneWay = test("Boarding/aOneWayStreetIsNeverDrivenAgainstItsDirection") = []
{
    auto walker = PlanVector {centreX + 9.0, 80.0};

    for (auto yaw: {uptown, downtown, pi / 2.0})
    {
        auto up = Street {TravelDirection::StartToEnd}.carFor(walker, yaw);
        auto down = Street {TravelDirection::EndToStart}.carFor(walker, yaw);

        check(up && facesTowards(*up, uptown));
        check(down && facesTowards(*down, downtown));
    }
};

auto tReach = test("Boarding/noCarAppearsForAWalkerTooFarFromAStreet") = []
{
    auto street = Street {TravelDirection::BothWays};

    check(street.carFor({centreX + 169.0, 80.0}, uptown).has_value());
    check(!street.carFor({centreX + 171.0, 80.0}, uptown).has_value());
};

auto tReachFromTheAir = test("Boarding/aStreetIsFoundFromFurtherAwayInTheAir") = []
{
    auto street = Street {TravelDirection::BothWays};
    auto isFound = [&](double distance)
    {
        return street.streets
            .findPlaceFromTheAir(street.world, {centreX + distance, 80.0}, uptown)
            .has_value();
    };

    check(isFound(195.0));
    check(!isFound(197.0));
};

auto tOnlyStreets = test("Boarding/pathsAndNarrowStreetsAreNotUsed") = []
{
    auto walker = PlanVector {centreX + 9.0, 80.0};
    auto street = Street {TravelDirection::BothWays};

    auto path = street.tiles;
    path[0].streets[0].roadClass = World::RoadClass::Path;
    check(!PickupStreets {path}.findPlaceForCar(street.world, walker, uptown));

    auto narrow = street.tiles;
    narrow[0].streets[0].halfWidth = 1.8f;
    check(!PickupStreets {narrow}.findPlaceForCar(street.world, walker, uptown));

    narrow[0].streets[0].halfWidth = 1.9f;
    check(PickupStreets {narrow}
              .findPlaceForCar(street.world, walker, uptown)
              .has_value());
};

auto tOverhang = test("Boarding/theCarAppearsClearOfABuildingOverTheRoad") = []
{
    auto building = block({centreX - 20.f, 74.f}, {centreX + 7.f, 86.f});
    auto street = Street {TravelDirection::StartToEnd, {building}};
    auto car = street.carFor({centreX + 9.0, 80.0}, uptown);

    check(car && isOnOpenRoad(street.world, *car));
    check(car && std::abs(car->z - 80.0) > 8.0);
};

auto tOnTheRoad = test("Boarding/theCarNeverAppearsOnTopOfTheWalker") = []
{
    auto street = Street {TravelDirection::StartToEnd};

    for (auto x: {-3.0, -1.0, 0.0, 1.0, 3.0})
    {
        auto walker = PlanVector {centreX + x, 80.0};
        auto car = street.carFor(walker, uptown);

        check(car && isOnOpenRoad(street.world, *car));

        if (car)
            check(std::abs(car->x - walker.x) > 1.28
                  || std::abs(car->z - walker.z) > 2.73);
    }
};

auto tCityTwoWay = test("Boarding/fromAPavementOfAmsterdamAvenueUptown") = []
{
    auto walker = PlanVector {-2388.5, -13355.0};

    check(std::cos(checkedCarFromPavement(walker, uptown).yaw) > 0.9);
    check(std::cos(checkedCarFromPavement(walker, downtown).yaw) < -0.9);
};

auto tCityOneWay = test("Boarding/fromAPavementOfFifthAvenueOnlyDowntown") = []
{
    auto walker = PlanVector {-335.0, -3136.0};

    for (auto yaw: {uptown, downtown})
        check(std::cos(checkedCarFromPavement(walker, yaw).yaw) < -0.9);
};

auto tCityPark = test("Boarding/fromThePavementBesideCentralPark") = []
{
    auto walker = PlanVector {-686.0, -8382.0};
    check(std::cos(checkedCarFromPavement(walker, downtown).yaw) < -0.9);
};

auto tSoho = test("Boarding/fromAPavementInSoho") = []
{ checkedCarFromPavement({6.0, -73.2}, uptown); };

auto tNoStreet = test("Boarding/noLaneIsNearEnoughInAMeadowOrTheRiver") = []
{
    auto northMeadow = PlanVector {-1000.0, -7700.0};
    auto hudson = PlanVector {-2750.0, -3000.0};
    auto eastRiver = PlanVector {1750.0, -3000.0};

    for (auto walker: {northMeadow, hudson, eastRiver})
        check(!city().streets.findPlaceForCar(city().world, walker, uptown));
};

auto tWholeCity = test("Boarding/worksFromPavementsAllOverTheCity") = []
{
    constexpr auto tileStride = 12;
    auto numWalkers = 0;
    auto numCars = 0;
    auto numWaysOut = 0;

    for (auto index = 0; index < city().tiles.size(); index += tileStride)
        for (auto& pavement: city().tiles[index].sidewalks)
        {
            auto start = pavement.path[0];
            ++numWalkers;

            auto pose = city().streets.findPlaceForCar(
                city().world, {start.x, start.z}, pavement.route);

            if (!pose)
                continue;

            ++numCars;
            check(isOnOpenRoad(city().world, *pose));
            check(city().allowsTravelAt(*pose));

            auto car = parkedAt(*pose);
            auto place = findWayOut(city().world, car);

            if (!place)
                continue;

            ++numWaysOut;
            check(isPlaceToStand(city().world, *place));
            check(distanceTo(*place, car) < 15.0);
        }

    check(numWalkers > 300);
    check(numCars > numWalkers * 0.98);
    check(numWaysOut == numCars);
};

auto tPavementFirst = test("Boarding/theDriverGetsOutOntoThePavement") = []
{
    auto street = Street {TravelDirection::BothWays};

    for (auto side: {-1.0, 1.0})
    {
        auto car = Car {.x = centreX + side * 4.8, .z = 80.0};
        auto place = findWayOut(street.world, car);

        check(place && isPlaceToStand(street.world, *place));
        check(place && !street.world.isRoad(place->position));
        check(place && distanceTo(*place, car) < 1.6);
        check(place && (place->position.x - car.x) * side > 0.0);
    }
};

auto tWallBeside = test("Boarding/aWallOnOneSideLeavesTheOther") = []
{
    for (auto side: {-1.f, 1.f})
    {
        auto car = Car {.x = centreX, .z = 80.0};

        // Thin enough that the pavement behind it is within the search.
        auto nearFace = centreX + side * 1.1f;
        auto farFace = centreX + side * 2.f;
        auto wall = block({std::min(nearFace, farFace), 0.f},
                          {std::max(nearFace, farFace), 160.f});
        auto street = Street {TravelDirection::BothWays, {wall}};
        auto place = findWayOut(street.world, car);

        check(place && isPlaceToStand(street.world, *place));
        check(place && (place->position.x - car.x) * side < -1.5);
    }
};

auto tBothSides = test("Boarding/wallsOnBothSidesStillLeaveAPlaceToStand") = []
{
    auto walls = Buildings {block({centreX - 20.f, 0.f}, {centreX - 1.1f, 160.f}),
                            block({centreX + 1.1f, 0.f}, {centreX + 20.f, 160.f})};
    auto street = Street {TravelDirection::BothWays, walls};
    auto place = findWayOut(street.world, {.x = centreX, .z = 80.0});

    check(place && isPlaceToStand(street.world, *place));
    check(place && std::abs(place->position.x - centreX) < 1.1f);
};

bool isInTheWayOf(const Body& movingCar, PlanVector point)
{
    auto axes = PlanAxes {movingCar.pose.yaw};
    auto offset =
        PlanVector {point.x - movingCar.pose.x, point.z - movingCar.pose.z};

    return std::abs(axes.alongOf(offset)) < movingCar.halfLength + 1.5
           && std::abs(axes.acrossOf(offset)) < movingCar.halfWidth + 0.44;
}

Body movingCarAt(double x, double z)
{
    return Body::box({x, z, uptown}, 2.4, 0.92, 1490.0);
}

auto tOutOfTraffic = test("Boarding/theDriverDoesNotGetOutInTheWayOfMovingCars") = []
{
    auto street = Street {TravelDirection::BothWays};
    auto car = Car {.x = centreX, .z = 80.0};

    for (auto side: {-1.0, 1.0})
    {
        auto traffic = eacp::Vector<Body> {movingCarAt(centreX + side * 3.0, 80.0),
                                           movingCarAt(centreX + side * 3.0, 86.0),
                                           movingCarAt(centreX - side * 3.0, 85.0)};
        auto place = findWayOut(street.world, car, traffic);

        check(place && isPlaceToStand(street.world, *place));

        for (auto& other: traffic)
            check(place
                  && !isInTheWayOf(other, {place->position.x, place->position.z}));
    }

    auto everywhere = eacp::Vector<Body> {Body::box({centreX, 80.0}, 90, 90, 1.0)};
    check(!findWayOut(street.world, car, everywhere));
};

auto tIntoTraffic = test("Boarding/aCarDoesNotAppearOnMovingCars") = []
{
    auto street = Street {TravelDirection::StartToEnd};
    auto walker = PlanVector {centreX - 9.0, 80.0};
    auto usual = street.carFor(walker, uptown);
    check(usual.has_value());

    if (!usual)
        return;

    for (auto ahead: {-6.0, -3.0, 0.0, 3.0, 6.0})
    {
        auto traffic = eacp::Vector<Body> {movingCarAt(usual->x, usual->z + ahead)};
        auto pose =
            street.streets.findPlaceForCar(street.world, walker, uptown, traffic);
        check(pose.has_value());

        if (!pose)
            continue;

        auto other = traffic[0];
        other.halfLength += 1.5;
        other.halfWidth += 0.44;
        check(!contactBetween(bodyOf({.x = pose->x, .z = pose->z, .yaw = pose->yaw}),
                              other));
    }
};

auto tMoving = test("Boarding/aMovingCarCannotBeLeft") = []
{
    auto street = Street {TravelDirection::BothWays};
    auto atRest = Car {.x = centreX, .z = 80.0};
    check(findWayOut(street.world, atRest).has_value());

    auto fast = atRest;
    fast.speed = 20.0;
    auto rollingBack = atRest;
    rollingBack.speed = -0.03;
    auto sliding = atRest;
    sliding.slide = 0.07;
    auto spinning = atRest;
    spinning.spin = -0.05;

    for (auto& car: {fast, rollingBack, sliding, spinning})
    {
        check(!canLeave(car));
        check(!findWayOut(street.world, car));
    }
};

auto tHandbrake = test("Boarding/theHandbrakeStopsTheCarForGettingOut") = []
{
    auto car = Car {.speed = 20.0};
    auto numFrames = 0;

    while (!canLeave(car) && numFrames < 600)
    {
        car.advance({.handbrake = true}, {}, 1.0 / 60.0);
        ++numFrames;
    }

    check(canLeave(car));
    check(numFrames > 60 && numFrames < 150);
};
} // namespace BoardingTests
