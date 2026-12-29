#include <blendiny/Movement/Boarding.h>
#include <blendiny/World/TileArchive.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>

using namespace nano;

namespace StreetDirectionTests
{
using namespace blendiny;
using Movement::Car;
using Movement::CarPose;
using Movement::CollisionWorld;
using Movement::DriverInput;
using Movement::PickupStreets;
using World::PointXZ;
using World::StreetSegment;
using World::TravelDirection;

using Tiles = eacp::Vector<World::Tile>;

constexpr auto pi = std::numbers::pi;
constexpr auto slightlyOff = 0.05;

StreetSegment segment(PointXZ start,
                      PointXZ end,
                      TravelDirection direction = TravelDirection::BothWays)
{
    return {.start = start, .end = end, .halfWidth = 6.f, .direction = direction};
}

PickupStreets streetsOf(std::initializer_list<StreetSegment> segments)
{
    auto tile = World::Tile {};

    for (auto& street: segments)
        tile.streets.add(street);

    auto tiles = Tiles {tile};
    return PickupStreets {tiles};
}

// Runs uptown along x = 0.
StreetSegment avenue(TravelDirection direction = TravelDirection::BothWays)
{
    return segment({0.f, 200.f}, {0.f, -200.f}, direction);
}

StreetSegment crossStreet()
{
    return segment({-200.f, 0.f}, {200.f, 0.f});
}

double yawAfterASecond(const PickupStreets& streets,
                       CarPose start,
                       const DriverInput& input = {.throttle = 0.2})
{
    constexpr auto framesPerSecond = 60;
    auto car = Car {.x = start.x, .z = start.z, .yaw = start.yaw, .speed = 10.0};

    for (auto index = 0; index < framesPerSecond; ++index)
        car.advance(input,
                    {.laneYaw = streets.yawAlongStreet(car.pose())},
                    1.0 / framesPerSecond);

    return car.yaw;
}

bool isAngleNear(double angle, double expected, double tolerance)
{
    return std::abs(std::remainder(angle - expected, 2.0 * pi)) < tolerance;
}

auto tStraightens = test("StreetDirection/aReleasedWheelStraightensTheCar") = []
{
    for (auto direction: {TravelDirection::BothWays,
                          TravelDirection::StartToEnd,
                          TravelDirection::EndToStart})
        for (auto along: {0.0, pi})
            for (auto off: {-slightlyOff, slightlyOff})
            {
                auto streets = streetsOf({avenue(direction)});
                auto yaw = yawAfterASecond(streets, {2.0, 0.0, along + off});
                check(isAngleNear(yaw, along, 0.005));
            }
};

auto tSteered = test("StreetDirection/aSteeredCarIsLeftAlone") = []
{
    auto streets = streetsOf({avenue()});
    auto input = DriverInput {.throttle = 0.2, .steering = -0.001};
    auto yaw = yawAfterASecond(streets, {2.0, 100.0, slightlyOff}, input);
    check(yaw >= slightlyOff);
};

auto tOffStreet = test("StreetDirection/aCarOffTheStreetIsLeftAlone") = []
{
    auto streets = streetsOf({avenue()});
    check(streets.yawAlongStreet({6.9, 0.0, slightlyOff}).has_value());
    check(!streets.yawAlongStreet({7.1, 0.0, slightlyOff}));
    check(!streets.yawAlongStreet({0.0, 208.0, slightlyOff}));
    check(!streetsOf({}).yawAlongStreet({}));

    auto yaw = yawAfterASecond(streets, {8.0, 0.0, slightlyOff});
    check(isAngleNear(yaw, slightlyOff, 1.0e-9));
};

auto tAcross = test("StreetDirection/aCarTurnedAwayFromTheStreetIsLeftAlone") = []
{
    auto streets = streetsOf({avenue()});
    check(streets.yawAlongStreet({0.0, 0.0, 0.5}).has_value());
    check(!streets.yawAlongStreet({0.0, 0.0, 0.6}));
    check(!streets.yawAlongStreet({0.0, 0.0, pi / 2.0}));
};

auto tJunction = test("StreetDirection/aCrossingStreetCanTakeOverInAJunction") = []
{
    auto streets = streetsOf({avenue(), crossStreet()});

    check(streets.yawAlongStreet({2.0, 0.0, slightlyOff}).has_value());
    check(!streets.yawAlongStreet({4.0, 0.0, slightlyOff}));
    check(streets.yawAlongStreet({4.0, 20.0, slightlyOff}).has_value());
};

const Tiles& archivedTiles()
{
    static const auto tiles = World::TileArchive::embedded().loadAll();
    return tiles;
}

const PickupStreets& cityStreets()
{
    static const auto streets = PickupStreets {archivedTiles()};
    return streets;
}

auto tSohoStreets = test("StreetDirection/sohosStreetsAreFollowedToo") = []
{
    auto greeneStreet = CarPose {0.0, -73.0, slightlyOff};
    auto yaw = cityStreets().yawAlongStreet(greeneStreet);
    check(yaw && isAngleNear(*yaw, 0.0, 0.02));
};

// Looks at every street of the city, as far away as the original does.
std::optional<double> yawFromAllStreets(const CarPose& car)
{
    constexpr auto originalReach = 116.0;
    auto facingX = std::sin(car.yaw);
    auto facingZ = -std::cos(car.yaw);
    auto lowestScore = std::numeric_limits<double>::infinity();
    auto yaw = std::optional<double> {};

    for (auto& tile: archivedTiles())
        for (auto& street: tile.streets)
        {
            if (street.roadClass != World::RoadClass::Street
                || street.halfWidth < 1.85f)
                continue;

            auto x = (double) street.end.x - street.start.x;
            auto z = (double) street.end.z - street.start.z;
            auto length = std::hypot(x, z);

            if (length < 0.5)
                continue;

            x /= length;
            z /= length;

            auto fromStartX = car.x - street.start.x;
            auto fromStartZ = car.z - street.start.z;
            auto along = std::clamp(fromStartX * x + fromStartZ * z, 0.0, length);
            auto distance =
                std::hypot(fromStartX - along * x, fromStartZ - along * z);
            auto alignment = x * facingX + z * facingZ;
            auto score = distance * distance + 10.0 * (1.0 - std::abs(alignment));

            if (distance > originalReach || score >= lowestScore)
                continue;

            lowestScore = score;
            yaw.reset();

            if (distance < street.halfWidth + 1.0 && std::abs(alignment) > 0.85)
                yaw = std::atan2(x, -z) + (alignment < 0.0 ? pi : 0.0);
        }

    return yaw;
}

auto tWholeCity = test("StreetDirection/agreesWithASearchOfTheWholeCity") = []
{
    constexpr auto streetsBetweenSamples = 400;
    auto numStreets = 0;
    auto numFollowed = 0;
    auto numLeftAlone = 0;

    for (auto& tile: archivedTiles())
        for (auto& street: tile.streets)
        {
            if (numStreets++ % streetsBetweenSamples != 0)
                continue;

            auto along = std::atan2((double) street.end.x - street.start.x,
                                    (double) street.start.z - street.end.z);

            for (auto beside: {0.0, 5.0, 11.0})
            {
                auto pose = CarPose {street.start.x + beside, street.start.z, along};
                auto expected = yawFromAllStreets(pose);
                auto yaw = cityStreets().yawAlongStreet(pose);

                check(yaw.has_value() == expected.has_value());
                check(!yaw || !expected || isAngleNear(*yaw, *expected, 1.0e-6));
                ++(yaw ? numFollowed : numLeftAlone);
            }
        }

    check(numFollowed > 20);
    check(numLeftAlone > 20);
};

auto tSohoBounds = test("StreetDirection/sohoEndsAtItsOuterBuildingFronts") = []
{
    auto world = CollisionWorld::ofCity({}, World::CityPlan::embedded());
    auto soho = World::Soho::embedded();
    auto& first = soho.northSouthStreets.front();
    auto& last = soho.eastWestStreets.back();
    auto west = (double) first.centre - first.halfWidth;
    auto south = (double) last.centre + last.halfWidth;

    check(world.isInSoho({0.0, -73.0}));
    check(world.isInSoho({west + 0.1, south - 0.1}));
    check(!world.isInSoho({west - 0.1, south - 0.1}));
    check(!world.isInSoho({west + 0.1, south + 0.1}));
    check(!world.isInSoho({-2388.5, -13355.0}));

    auto withoutSoho = CollisionWorld {Movement::GroundLevels {{}},
                                       Movement::Footprints {{}, {}},
                                       World::Terrain::embedded()};
    check(!withoutSoho.isInSoho({0.0, -73.0}));
};
} // namespace StreetDirectionTests
