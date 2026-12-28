#include <blendiny/Movement/Boarding.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace ParkedBodiesTests
{
using namespace nano;
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::Maths::nearlyEqual;

using Bodies = eacp::Vector<Body>;

constexpr auto quarterTurn = std::numbers::pi / 2.0;
constexpr auto frameSeconds = 1.0 / 60.0;
constexpr auto clearance = CollisionWorld::parkedBodyClearance;

constexpr auto halfLength = 2.4;
constexpr auto halfWidth = 0.9;

// The middle of the tile below.
constexpr auto middle = PlanVector {4080.0, 80.0};

Body parkedAt(double x, double z, double yaw = 0.0)
{
    return {.pose = {x, z, yaw}, .halfLength = halfLength, .halfWidth = halfWidth};
}

// Cars one behind the other along z, centred on the middle.
Bodies rowWithGaps(double gap, int numCars = 5)
{
    auto row = Bodies {};
    auto spacing = 2.0 * halfLength + gap;

    for (auto index = 0; index < numCars; ++index)
    {
        auto fromMiddle = index - (numCars - 1) / 2.0;
        auto& car = row.create(parkedAt(middle.x, middle.z + fromMiddle * spacing));
        car.id = index + 1;
    }

    return row;
}

// A tile of road, east of the terrain's grid, where the terrain's height is 0.
CollisionWorld roadWith(const Bodies& bodies)
{
    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = {{0.f, 0.f}, {160.f, 0.f}, {160.f, 160.f}, {0.f, 160.f}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto tile = World::Tile {};
    tile.key = {25, 0};
    tile.ground = {road};

    auto tiles = eacp::Vector<World::Tile> {tile};
    auto world = CollisionWorld {
        GroundLevels {tiles}, Footprints {tiles}, World::Terrain::embedded()};
    world.setParkedBodies(ParkedBodies {bodies});
    return world;
}

struct WalkResult
{
    PlanVector end;
    bool enteredABody = false;
};

WalkResult walkFrom(const CollisionWorld& world,
                    PlanVector start,
                    const WalkerInput& input,
                    double seconds)
{
    auto walker = Walker {world, start};
    auto result = WalkResult {};

    for (auto elapsed = 0.0; elapsed < seconds; elapsed += frameSeconds)
    {
        walker.update(world, input, frameSeconds);
        result.enteredABody |=
            world.getParkedBodies().isWithin(walker.getPosition(), clearance - 0.02)
            || !world.getParkedBodies().near(walker.getPosition(), 0.0).empty();
    }

    result.end = walker.getPosition();
    return result;
}

auto tGrid = test("ParkedBodies/findsTheSameAsLookingAtEveryBody") = []
{
    auto bodies = Bodies {};

    for (auto index = 0; index < 400; ++index)
        bodies.add(parkedAt(std::fmod(index * 37.77, 300.0) - 150.0,
                            std::fmod(index * 91.13, 500.0) - 100.0,
                            index * 0.61));

    auto parked = ParkedBodies {bodies};
    check(parked.size() == 400);

    for (auto index = 0; index < 500; ++index)
    {
        auto area = parkedAt(std::fmod(index * 17.31, 340.0) - 170.0,
                             std::fmod(index * 71.97, 540.0) - 120.0,
                             index * 0.37);
        auto expected =
            std::ranges::any_of(bodies,
                                [&](const Body& body)
                                { return contactBetween(area, body).has_value(); });
        check(parked.overlap(area) == expected);

        auto point = PlanVector {area.pose.x, area.pose.z};
        auto speck = Body {.pose = area.pose, .halfLength = 1e-9, .halfWidth = 1e-9};
        auto isCovered =
            std::ranges::any_of(bodies,
                                [&](const Body& body)
                                { return contactBetween(speck, body).has_value(); });
        check(!parked.near(point, 0.0).empty() == isCovered);
    }
};

auto tNone = test("ParkedBodies/noneAreFoundWhereThereAreNone") = []
{
    auto none = ParkedBodies {};
    check(!none.isWithin(middle, 5.0));
    check(!none.overlap(parkedAt(middle.x, middle.z)));
    check(none.near(middle, 100.0).empty());
    check(none.pushOut(middle, 1.0).x == middle.x);
};

auto tNear = test("ParkedBodies/nearGivesThoseThatReachIntoTheCircle") = []
{
    auto row = rowWithGaps(1.0);
    auto parked = ParkedBodies {row};
    auto beside = PlanVector {middle.x + halfWidth + 1.0, middle.z};

    check(parked.near(beside, 0.9).empty());
    check(parked.near(beside, 1.1).size() == 1);
    check(parked.near(beside, 1.1)[0].id == 3);
    check(parked.near(middle, 100.0).size() == 5);
};

auto tMove = test("ParkedBodies/aMovedOneIsFoundOnlyWhereItIsNow") = []
{
    auto row = rowWithGaps(1.0);

    for (auto& body: row)
        body.mass = 1500.0;

    auto original = ParkedBodies {row};
    auto parked = original;
    check(parked.near(middle, 0.0)[0].mass == Body::unmovable);
    parked.letThemMove();
    check(parked.near(middle, 0.0)[0].mass == 1500.0);

    auto away = PlanVector {middle.x + 9.0, middle.z};
    auto moved = parkedAt(away.x, away.z, quarterTurn);
    moved.id = 3;
    parked.move(moved);
    auto changes = parked.changeCount();

    for (auto count = 0; count < 2; ++count)
    {
        check(!parked.isWithin(middle, 0.1));
        check(parked.near(middle, 0.0).empty());
        check(!parked.overlap(parkedAt(middle.x, middle.z)));
        check(parked.isWithin(away, 0.0));
        check(parked.pushOut(away, clearance).z != away.z);
        check(parked.near(middle, 100.0).size() == 5);
        check(parked.find(3, away)->pose.x == away.x);
        parked.move(moved);
    }

    check(parked.changeCount() > changes);
    check(parked.getMoved().size() == 1);
    check(parked.getMoved()[0].parkingPlace.pose.x == middle.x);
    check(original.getMoved().empty() && original.isWithin(middle, 0.0));

    parked.putBack(3);
    check(parked.getMoved().empty());
    check(parked.isWithin(middle, 0.0) && !parked.isWithin(away, 0.0));
};

auto tSlide = test("ParkedBodies/aWalkerSlidesAlongARow") = []
{
    auto world = roadWith(rowWithGaps(0.2));

    for (auto side: {-1.0, 1.0})
        for (auto run: {0.0, 1.0})
        {
            auto start =
                PlanVector {middle.x + side * (halfWidth + 0.3), middle.z + 12.0};
            auto towardsRow = -side * 0.35;
            auto seconds = run > 0.0 ? 4.0 : 10.0;
            auto walk = walkFrom(world,
                                 start,
                                 {.forward = 1.0, .run = run, .yaw = towardsRow},
                                 seconds);

            check(!walk.enteredABody);
            check(walk.end.z < middle.z - 8.0);
        }
};

auto tCorners = test("ParkedBodies/aCarStickingOutALittleDoesNotStopAWalker") = []
{
    auto row = rowWithGaps(0.5);
    row[2].halfWidth += 0.25;
    auto world = roadWith(row);
    auto start = PlanVector {middle.x + halfWidth + 0.2, middle.z + 10.0};
    auto walk = walkFrom(world, start, {.forward = 1.0, .yaw = -0.1}, 9.0);

    check(!walk.enteredABody);
    check(walk.end.z < middle.z - 8.0);
};

auto tHeadOnWalk = test("ParkedBodies/aWalkerStopsAtACarEvenWhenJumping") = []
{
    auto world = roadWith(rowWithGaps(0.2));
    auto start = PlanVector {middle.x + 4.0, middle.z};

    for (auto jump: {false, true})
    {
        auto walk =
            walkFrom(world,
                     start,
                     {.forward = 1.0, .run = 1.0, .jump = jump, .yaw = -quarterTurn},
                     2.0);

        check(!walk.enteredABody);
        check(nearlyEqual(walk.end.x, middle.x + halfWidth + clearance, 0.01));
    }
};

auto tGap = test("ParkedBodies/aWalkerPassesBetweenCarsOnlyWhereThereIsRoom") = []
{
    // With four cars a gap is in the middle.
    auto crossed = [](double gap)
    {
        auto world = roadWith(rowWithGaps(gap, 4));
        auto start = PlanVector {middle.x + 3.0, middle.z + 0.02};
        auto walk = walkFrom(world, start, {.forward = 1.0, .yaw = -quarterTurn}, 3);

        check(!walk.enteredABody);
        return walk.end.x < middle.x - halfWidth - clearance;
    };

    check(crossed(0.8));
    check(crossed(0.35));
    check(!crossed(0.2));
    check(!crossed(0.05));
};

auto tTrapped = test("ParkedBodies/aWalkerInsideACarComesOut") = []
{
    auto world = roadWith(rowWithGaps(0.5));
    auto start = PlanVector {middle.x + 0.3, middle.z + 0.5};
    auto walk = walkFrom(world, start, {.forward = 1.0}, 0.1);

    check(!world.getParkedBodies().isWithin(walk.end, clearance - 0.02));
};

auto tStanding = test("ParkedBodies/nobodyStartsStandingInACar") = []
{
    auto world = roadWith(rowWithGaps(0.3));

    for (auto x = -2.0; x <= 2.0; x += 0.25)
        for (auto z = -4.0; z <= 4.0; z += 0.5)
        {
            auto wanted = PlanVector {middle.x + x, middle.z + z}.rounded();
            auto place = findStandingPlace(world, wanted);

            check(place.has_value());
            check(place
                  && !world.getParkedBodies().isWithin(
                      {place->position.x, place->position.z}, 0.31));
        }
};

auto tWayOut = test("ParkedBodies/theDriverGetsOutBesideARowNotIntoIt") = []
{
    for (auto side: {-1.0, 1.0})
    {
        auto world = roadWith(rowWithGaps(0.3));
        auto car = Car {.x = middle.x + side * 2.1, .z = middle.z};
        auto place = findWayOut(world, car);

        check(place.has_value());
        check(place
              && !world.getParkedBodies().isWithin(
                  {place->position.x, place->position.z}, 0.31));
        check(place && (place->position.x - car.x) * side > 0.0);
    }
};

auto tAppears = test("ParkedBodies/aCarForThePlayerAppearsInAFreeLane") = []
{
    auto street = World::StreetSegment {};
    street.start = {(float) middle.x, 155.f};
    street.end = {(float) middle.x, 5.f};
    street.halfWidth = 6.f;
    street.direction = World::TravelDirection::StartToEnd;

    auto tile = World::Tile {};
    tile.streets = {street};
    auto tiles = eacp::Vector<World::Tile> {tile};
    auto streets = PickupStreets {tiles};
    auto walker = PlanVector {middle.x + 9.0, middle.z};

    auto empty = roadWith({});
    auto usual = streets.findPlaceForCar(empty, walker, 0.0);
    check(usual && std::abs(usual->x - middle.x) < 0.1);

    auto world = roadWith(rowWithGaps(0.5, 12));
    auto place = streets.findPlaceForCar(world, walker, 0.0);
    check(place.has_value());

    if (!place)
        return;

    auto car = Car {.x = place->x, .z = place->z, .yaw = place->yaw};
    check(std::abs(place->x - middle.x) > 2.0);
    check(!world.getParkedBodies().overlap(bodyOf(car)));
};

struct Drive
{
    Drive(const Bodies& bodies, const Car& start)
        : world(roadWith(bodies))
        , car(start)
    {
    }

    void run(const DriverInput& input, double seconds)
    {
        for (auto elapsed = 0.0; elapsed < seconds; elapsed += frameSeconds)
        {
            auto before = car;
            auto near = world.getParkedBodies().near({car.x, car.z}, 6.0);
            car.advance(input, {}, world, std::span {near}, frameSeconds);

            auto speed = std::hypot(before.speed, before.slide);
            auto moved = std::hypot(car.x - before.x, car.z - before.z);
            leaped |= moved > (speed + 0.5) * frameSeconds + 0.01;
            overlapped |= world.getParkedBodies().overlap(bodyOf(car));
        }
    }

    CollisionWorld world;
    Car car;
    bool leaped = false;
    bool overlapped = false;
};

auto tHitSide = test("ParkedBodies/thePlayersCarStopsAgainstARow") = []
{
    for (auto speed: {5.0, 15.0})
    {
        auto start = Car {
            .x = middle.x + 8.0, .z = middle.z, .yaw = -quarterTurn, .speed = speed};
        auto drive = Drive {rowWithGaps(0.5), start};
        drive.run({.throttle = 0.5}, 3.0);

        auto rest = drive.car;
        drive.run({.throttle = 1.0}, 1.0);

        check(!drive.overlapped && !drive.leaped);
        check(std::abs(drive.car.speed) < 0.5);
        check(std::hypot(drive.car.x - rest.x, drive.car.z - rest.z) < 0.05);
        check(nearlyEqual(rest.x, middle.x + halfWidth + 2.465, 0.1));
    }
};

auto tGlanceAlongRow = test("ParkedBodies/thePlayersCarScrapesAlongARow") = []
{
    for (auto speed: {5.0, 15.0})
    {
        auto start = Car {
            .x = middle.x + 3.6, .z = middle.z + 12.0, .yaw = -0.25, .speed = speed};
        auto drive = Drive {rowWithGaps(0.5, 9), start};
        drive.run({}, 1.5);

        check(!drive.overlapped && !drive.leaped);
        check(drive.car.lastHit && drive.car.lastHit->bodyId > 0);
        check(drive.car.speed < speed - 1.0);
        check(drive.car.z < start.z - 3.0);
    }
};
} // namespace ParkedBodiesTests
