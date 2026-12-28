#include <blendiny/City/SolidPosts.h>
#include <blendiny/City/StreetFurniture.h>
#include <blendiny/Movement/Boarding.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace StreetFurnitureTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using Movement::CollisionWorld;
using Movement::PlanVector;
using Render::StreetObject;
using Render::StreetObjectShape;
using World::Furniture;
using World::FurnitureKind;
using World::PointXZ;

using Tiles = eacp::Vector<World::Tile>;
using FurnitureTiles = eacp::Vector<eacp::Vector<StreetObject>>;

struct FurnishedCity
{
    FurnishedCity() { world.setPosts(City::solidPostsOf(tiles)); }

    Tiles tiles = World::TileArchive::embedded().loadAll();
    CollisionWorld world =
        CollisionWorld::ofCity(tiles, World::CityPlan::embedded());
    FurnitureTiles furniture = City::streetFurnitureOf(tiles, world);
};

const FurnishedCity& furnishedCity()
{
    static const auto shared = FurnishedCity {};
    return shared;
}

int numberOf(std::initializer_list<StreetObjectShape> shapes)
{
    auto count = 0;

    for (auto& tile: furnishedCity().furniture)
        for (auto& object: tile)
            for (auto shape: shapes)
                count += object.shape == shape;

    return count;
}

// East of the terrain's grid, where its height is 0.
constexpr auto flatPlace = PointXZ {4080.f, 80.f};

Tiles tileWith(const Furniture& furniture)
{
    auto tile = World::Tile {};
    tile.key = {25, 0};
    tile.furniture = {furniture};
    return {tile};
}

CollisionWorld emptyWorld()
{
    const auto noTiles = Tiles {};

    return {Movement::GroundLevels {noTiles},
            Movement::Footprints {noTiles},
            World::Terrain::embedded()};
}

Movement::Posts postsOf(FurnitureKind kind, float yaw = 0.f)
{
    return City::solidPostsOf(
        tileWith({.kind = kind, .position = flatPlace, .yaw = yaw}));
}

auto tCounts = test("StreetFurniture/drawsAllOfEachKind") = []
{
    using enum StreetObjectShape;

    check(numberOf({Hydrant}) == 12342);
    check(numberOf({RingRack}) == 6899);
    check(numberOf({HoopRack}) == 2257);
    check(numberOf({Lamp, TallLamp, CurvedLamp}) == 7511);
    check(numberOf({WireBin}) == 932);
    check(numberOf({LinedBin}) == 2308);
    check(numberOf({BlueRecyclingBin}) == 913);
    check(numberOf({GreenRecyclingBin}) == 906);
    check(numberOf({CompactorBin}) == 346);
    check(numberOf({DarkRibbedBin}) == 1803);
    check(numberOf({GreenRibbedBin}) == 150);
    check(numberOf({BenchWithBack}) == 572);
    check(numberOf({BacklessBench}) == 249);
    check(numberOf({PhoneKiosk}) == 1203);
    check(numberOf({BusShelter}) == 742);
    check(numberOf({SubwayStairs}) == 527);
    check(numberOf({Newsstand}) == 235);
    check(numberOf({SubwayElevator}) == 29);
};

auto tExitLamps = test("StreetFurniture/subwayExitsHaveRedLamps") = []
{
    auto numRed = 0;
    auto numGreen = 0;

    for (auto& tile: furnishedCity().furniture)
        for (auto& object: tile)
            if (object.shape == StreetObjectShape::SubwayStairs)
            {
                numRed += object.tint == City::subwayExitLamp;
                numGreen += object.tint == City::subwayEntryLamp;
            }

    check(numRed == 20);
    check(numGreen == 507);
};

PlanVector besideFlatPlace(float yaw, double x, double z)
{
    const auto across = World::localXAxis(yaw);
    const auto forward = World::localZAxis(yaw);

    return {flatPlace.x + across.x * x + forward.x * z,
            flatPlace.z + across.z * x + forward.z * z};
}

// The original's shelters have their glass and bench at minus z, away from the road.
auto tShelterFronts = test("StreetFurniture/sheltersOpenTowardsTheRoad") = []
{
    constexpr auto toTheKerb = 3.f;
    auto& world = furnishedCity().world;
    auto numShelters = 0;
    auto numFacingRoad = 0;
    auto numWithTheirBackToIt = 0;

    for (auto& tile: furnishedCity().furniture)
        for (auto& object: tile)
        {
            if (object.shape != StreetObjectShape::BusShelter)
                continue;

            const auto forward = World::localZAxis(object.yaw);
            const auto isRoadAt = [&](float reach)
            {
                return world.isRoad({object.foot.x + forward.x * reach,
                                     object.foot.z + forward.z * reach});
            };

            ++numShelters;
            numFacingRoad += isRoadAt(toTheKerb);
            numWithTheirBackToIt += isRoadAt(-toTheKerb);
        }

    LOG("Of ",
        numShelters,
        " shelters ",
        numFacingRoad,
        " open towards a road, and ",
        numWithTheirBackToIt,
        " have one behind them");
    check(numFacingRoad > numShelters * 9 / 10);
    check(numWithTheirBackToIt < numShelters / 10);
};

auto tShelterWalls = test("StreetFurniture/onlyTheFrontOfAShelterLetsPeopleIn") = []
{
    constexpr auto yaw = 0.7f;
    constexpr auto clearance = CollisionWorld::postClearance - 0.011;
    const auto posts = postsOf(FurnitureKind::BusShelter, yaw);

    const auto isBlockedAt = [&](double x, double z)
    { return posts.isWithin(besideFlatPlace(yaw, x, z), clearance); };

    for (auto x = -1.9; x <= 1.9; x += 0.01)
        check(isBlockedAt(x, -0.555));

    for (auto z = -0.55; z <= 0.55; z += 0.01)
        check(isBlockedAt(1.741, z));

    for (auto z = -0.1; z <= 1.5; z += 0.01)
        check(!isBlockedAt(1.1, z));

    for (auto x = -2.5; x <= 1.4; x += 0.01)
        check(!isBlockedAt(x, 0.35));
};

auto tFilledKinds = test("StreetFurniture/nobodyGetsIntoAKioskOrAStairwell") = []
{
    struct Case
    {
        FurnitureKind kind;
        double width;
        double depth;
    };

    constexpr auto yaw = 0.7f;
    constexpr auto clearance = CollisionWorld::postClearance - 0.011;

    for (auto [kind, width, depth]:
         {Case {FurnitureKind::PhoneKiosk, 0.326, 0.815},
          Case {FurnitureKind::SubwayStairs, 4.192, 1.534},
          Case {FurnitureKind::Newsstand, 3.205, 1.416},
          Case {FurnitureKind::SubwayElevator, 2.21, 1.867}})
    {
        const auto posts = postsOf(kind, yaw);

        for (auto x = -width / 2.0; x <= width / 2.0; x += 0.02)
            for (auto z = -depth / 2.0; z <= depth / 2.0; z += 0.02)
                check(posts.isWithin(besideFlatPlace(yaw, x, z), clearance));

        const auto roomAway = 0.5 * depth + CollisionWorld::postClearance + 0.03;
        check(!posts.isWithin(besideFlatPlace(yaw, 0.0, roomAway), clearance));
        check(!posts.isWithin(besideFlatPlace(yaw, 0.0, -roomAway), clearance));
    }
};

auto tLampVariety = test("StreetFurniture/aFifthOfTheLampsHaveCurvedArms") = []
{
    using enum StreetObjectShape;

    const auto numLamps = numberOf({Lamp, TallLamp, CurvedLamp});
    const auto curved = (float) numberOf({CurvedLamp}) / (float) numLamps;
    const auto tall = (float) numberOf({TallLamp}) / (float) numLamps;

    check(std::abs(curved - 0.2f) < 0.03f);
    check(std::abs(tall - 0.8f / 3.f) < 0.03f);
};

auto tGround = test("StreetFurniture/standsOnTheGroundWithItsRecordsYaw") = []
{
    constexpr auto yaw = 1.25f;
    const auto tiles = City::streetFurnitureOf(
        tileWith(
            {.kind = FurnitureKind::Hydrant, .position = flatPlace, .yaw = yaw}),
        emptyWorld());

    check(tiles.size() == 1 && tiles[0].size() == 1);
    check(tiles[0][0].foot.x == flatPlace.x);
    check(tiles[0][0].foot.z == flatPlace.z);
    check(tiles[0][0].yaw == yaw);
    check(tiles[0][0].slopeAlongX == 0.f);
};

// The original's arms run along the lamp's own z axis: out over the road.
auto tArms = test("StreetFurniture/lampArmsReachOverTheRoad") = []
{
    auto& world = furnishedCity().world;
    auto numLamps = 0;
    auto numOverRoad = 0;
    auto numBehindOverRoad = 0;

    for (auto& tile: furnishedCity().furniture)
    {
        for (auto& object: tile)
        {
            using enum StreetObjectShape;

            if (object.shape != Lamp && object.shape != TallLamp
                && object.shape != CurvedLamp)
                continue;

            const auto forward = World::localZAxis(object.yaw);
            const auto isRoadAt = [&](float reach)
            {
                return world.isRoad({object.foot.x + forward.x * reach,
                                     object.foot.z + forward.z * reach});
            };

            ++numLamps;
            numOverRoad += isRoadAt(Render::lampArmReach);
            numBehindOverRoad += isRoadAt(-Render::lampArmReach);
        }
    }

    LOG("Of ",
        numLamps,
        " lamps ",
        numOverRoad,
        " hang over a road, and ",
        numBehindOverRoad,
        " would if they were turned round");
    check(numOverRoad > numLamps * 9 / 10);
    check(numBehindOverRoad < numLamps / 10);
};

auto tSolidKinds = test("StreetFurniture/onlyRacksLetCarsThrough") = []
{
    const auto centre = PlanVector {flatPlace.x, flatPlace.z};
    const auto car = Movement::Body {
        .pose = {centre.x, centre.z}, .halfLength = 2.4, .halfWidth = 0.9};

    for (auto kind: {FurnitureKind::Hydrant,
                     FurnitureKind::Lamp,
                     FurnitureKind::Bin,
                     FurnitureKind::Bench})
    {
        const auto posts = postsOf(kind);
        check(posts.isWithin(centre, 0.0));
        check(posts.overlap(car));
        check(!posts.near(centre, 1.0).empty());
    }

    const auto rack = postsOf(FurnitureKind::Rack);
    check(rack.isWithin(centre, 0.0));
    check(!rack.overlap(car));
    check(rack.near(centre, 1.0).empty());
};

auto tRows = test("StreetFurniture/nobodyWalksThroughABenchOrARack") = []
{
    struct Case
    {
        FurnitureKind kind;
        double halfLength;
    };

    constexpr auto yaw = 0.7f;
    const auto along = World::localXAxis(yaw);

    for (auto [kind, halfLength]:
         {Case {FurnitureKind::Bench, 1.143}, Case {FurnitureKind::Rack, 0.379}})
    {
        const auto posts = postsOf(kind, yaw);

        const auto isBlockedAt = [&](double distance)
        {
            return posts.isWithin(
                {flatPlace.x + along.x * distance, flatPlace.z + along.z * distance},
                CollisionWorld::postClearance - 0.011);
        };

        for (auto distance = -halfLength; distance <= halfLength; distance += 0.01)
            check(isBlockedAt(distance));

        check(!isBlockedAt(halfLength + CollisionWorld::postClearance + 0.01));
        check(!isBlockedAt(-halfLength - CollisionWorld::postClearance - 0.01));
    }
};

auto tStart = test("StreetFurniture/theStartPlacesStayStandable") = []
{
    auto& world = furnishedCity().world;
    auto withoutPosts = world;
    withoutPosts.setPosts({});

    constexpr auto places = std::array {
        PointXZ {-0.15f, -73.2f}, PointXZ {0.f, 0.f}, PointXZ {541.f, -5626.f}};

    for (auto wanted: places)
    {
        const auto before = Movement::findStandingPlace(withoutPosts, wanted);
        const auto after = Movement::findStandingPlace(world, wanted);
        check(before.has_value() && after.has_value());

        if (!before || !after)
            continue;

        check(std::hypot(after->position.x - before->position.x,
                         after->position.z - before->position.z)
              < 2.f);
        check(!world.getPosts().isWithin({after->position.x, after->position.z},
                                         0.249));
    }
};

auto tStanding = test("StreetFurniture/thereIsAPlaceToStandBesideAllOfIt") = []
{
    constexpr auto everyNth = 40;
    auto& world = furnishedCity().world;
    auto numObjects = 0;
    auto farthest = 0.f;

    for (auto& tile: furnishedCity().furniture)
    {
        for (auto& object: tile)
        {
            if (++numObjects % everyNth != 0)
                continue;

            const auto wanted = PointXZ {object.foot.x, object.foot.z};
            const auto place = Movement::findStandingPlace(world, wanted);
            check(place.has_value());

            if (place)
                farthest = std::max(farthest,
                                    std::hypot(place->position.x - wanted.x,
                                               place->position.z - wanted.z));
        }
    }

    LOG("The farthest place to stand beside street furniture is ",
        farthest,
        " m away");
    check(farthest < 25.f);
};
} // namespace StreetFurnitureTests
