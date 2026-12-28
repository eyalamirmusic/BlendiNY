#include "Common.h"

#include <blendiny/City/SolidPosts.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/StruckBodies.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

#include <map>
#include <numbers>

namespace DrivingAtLandmarksTests
{
using namespace nano;
using namespace blendiny;
using eacp::LOG;
using Movement::Body;
using Movement::Car;
using World::PointXZ;

constexpr auto grandCentralBin = 1035381;

constexpr auto uptown = 0.0;
constexpr auto east = std::numbers::pi * 0.5;
constexpr auto downtown = std::numbers::pi;
constexpr auto west = -east;

constexpr auto frameSeconds = 1.0 / 60.0;

const Landmarks::Landmark& terminal()
{
    return *Landmarks::findLandmark(grandCentralBin);
}

// A straight drive at full throttle, placed along the terminal's own axes.
struct Drive
{
    Drive(PointXZ start, double yaw, double speed)
    {
        auto [x, z] = terminal().frame.toWorld(start);
        car = {.x = x, .z = z, .yaw = yaw - terminal().frame.turn, .speed = speed};
        check(Movement::canPlaceCar(world, car.pose()));
    }

    void run(double seconds)
    {
        constexpr auto reachInOneFrame = 5.0;

        for (auto count = std::lround(seconds / frameSeconds); count > 0; --count)
        {
            auto bodies = world.getPosts().near({car.x, car.z}, reachInOneFrame);
            car.advance({.throttle = 1.0}, {}, world, bodies, frameSeconds);
        }
    }

    PointXZ place() const
    {
        auto& frame = terminal().frame;
        auto x = car.position().x - frame.centre.x;
        auto z = car.position().z - frame.centre.z;
        auto cosine = std::cos(frame.turn);
        auto sine = std::sin(frame.turn);

        return {x * cosine - z * sine, x * sine + z * cosine};
    }

    const Movement::CollisionWorld& world = city()->getWorld();
    Car car;
};

// A rectangle in the terminal's axes.
struct Block
{
    double overlapWith(const Body& body) const
    {
        auto& frame = terminal().frame;
        auto [x, z] = frame.toWorld(middle);
        auto block = Body::box({x, z, -frame.turn}, depth * 0.5, width * 0.5, 1.0);
        auto contact = Movement::contactBetween(body, block);
        return contact ? contact->depth : 0.0;
    }

    bool isTouchedBy(Body body) const
    {
        constexpr auto closest = 0.1;

        body.halfLength += closest;
        body.halfWidth += closest;
        return overlapWith(body) > 0.0;
    }

    PointXZ middle;
    double width = 0.0;
    double depth = 0.0;
};

constexpr auto ramp = Block {{0.37f, 198.83f}, 10.143, 56.0};
constexpr auto cafe = Block {{0.45f, 121.18f}, 10.1, 56.1};
constexpr auto westWing = Block {{-26.49f, 49.135f}, 32.985, 16.27};

Block viaductPier(float z)
{
    return {{5.f, z}, 1.38, 1.54};
}

Block openHallPier(float x)
{
    return {{x, 56.77f}, 1.58, 1.7};
}

// Corners of the car reach this far into any wall, because it only tests nine points.
constexpr auto deepestInWalls = 0.95;

// The posts in a pier meet the whole car.
constexpr auto deepestInPiers = 0.15;

void checkStopsAt(const Block& block,
                  PointXZ start,
                  double yaw,
                  double deepestAllowed)
{
    for (auto speed: {3.0, 12.0, 20.0})
    {
        auto drive = Drive {start, yaw, speed};
        auto deepest = 0.0;
        auto slowest = speed;
        auto touches = false;

        for (auto frame = 0; frame < 120; ++frame)
        {
            drive.run(frameSeconds);
            auto body = Movement::bodyOf(drive.car);
            deepest = std::max(deepest, block.overlapWith(body));
            slowest = std::min(slowest, drive.car.speed);
            touches |= block.isTouchedBy(body);
            check(Movement::canPlaceCar(drive.world, drive.car.pose()));
        }

        LOG("From ", start.x, ", ", start.z, " at ", speed, ": overlap ", deepest);
        check(touches);
        check(drive.car.lastHit.has_value());
        check(slowest < 0.5);
        check(deepest < deepestAllowed);
    }
}

auto tRamp = test("DrivingAtLandmarks/theRampStopsACar") = []
{
    for (auto z: {180.f, 200.f, 220.f})
    {
        checkStopsAt(ramp, {-10.f, z}, east, deepestInWalls);
        checkStopsAt(ramp, {11.f, z}, west, deepestInWalls);
    }

    checkStopsAt(ramp, {0.37f, 240.f}, uptown, deepestInWalls);
};

auto tPiers = test("DrivingAtLandmarks/thePiersStopACar") = []
{
    // Farther east a pole stands before them.
    for (auto x: {4.6f, 5.f})
    {
        checkStopsAt(viaductPier(171.12f), {x, 160.f}, downtown, deepestInPiers);
        checkStopsAt(viaductPier(148.72f), {x, 162.f}, uptown, deepestInPiers);
    }

    for (auto x: {-4.86f, 4.86f})
        for (auto offset: {-0.4f, 0.f, 0.4f})
            checkStopsAt(
                openHallPier(x), {x + offset, 66.f}, uptown, deepestInPiers);
};

auto tCafe = test("DrivingAtLandmarks/theCafeStopsACar") = []
{
    for (auto z: {105.f, 120.f, 135.f})
    {
        checkStopsAt(cafe, {-10.f, z}, east, deepestInWalls);
        checkStopsAt(cafe, {11.f, z}, west, deepestInWalls);
    }

    checkStopsAt(cafe, {0.4f, 80.f}, downtown, deepestInWalls);
};

auto tUnderTheDeck = test("DrivingAtLandmarks/theStreetsUnderTheDeckAreOpen") = []
{
    // On 42nd Street and on 41st.
    for (auto z: {72.f, 76.f, 80.f, 84.f, 160.f, 164.f})
        for (auto side: {-1.f, 1.f})
        {
            auto drive = Drive {{side * 14.f, z}, side < 0.f ? east : west, 10.0};
            drive.run(2.5);
            check(!drive.car.lastHit);
            check(drive.place().x * side < -14.f);
        }
};

auto tBesideTheRamp = test("DrivingAtLandmarks/parkAvenueBesideTheRampIsOpen") = []
{
    for (auto x: {-9.5f, 11.f})
    {
        auto drive = Drive {{x, 90.f}, downtown, 15.0};
        drive.run(8.0);
        check(!drive.car.lastHit);
        check(drive.place().z > 235.f);
    }
};

auto tStruck = test("DrivingAtLandmarks/struckCarsStopThere") = []
{
    constexpr auto halfLength = 2.36;
    constexpr auto halfWidth = 0.94;
    constexpr auto mass = 1490.0;

    struct Case
    {
        Block block;
        PointXZ start;
        double yaw = 0.0;
    };

    // From the sidewalk before them, because kerbs stop struck cars on the road.
    auto cases = {Case {westWing, {-25.f, 62.f}, uptown},
                  Case {openHallPier(4.86f), {4.86f, 62.f}, uptown},
                  Case {openHallPier(4.86f), {5.26f, 62.f}, uptown},
                  Case {openHallPier(-4.86f), {-4.86f, 62.f}, uptown}};

    for (auto& [block, start, yaw]: cases)
        for (auto speed: {8.0, 15.0})
        {
            auto [x, z] = terminal().frame.toWorld(start);
            auto body = Body::box(
                {x, z, yaw - terminal().frame.turn}, halfLength, halfWidth, mass);
            body.id = -1;
            body.velocity = {speed * std::sin(body.pose.yaw),
                             -speed * std::cos(body.pose.yaw)};

            auto struck = Movement::StruckBodies {};
            struck.strike(body);
            auto deepest = 0.0;
            auto touches = false;

            for (auto frame = 0; frame < 480; ++frame)
            {
                struck.advance(city()->getWorld(), {}, {}, frameSeconds);
                auto& now = struck.find(-1)->body;
                deepest = std::max(deepest, block.overlapWith(now));
                touches |= block.isTouchedBy(now);
            }

            auto isPier = block.width < 2.0;
            LOG("A struck car at ", speed, " m/s overlaps by ", deepest);
            check(touches);
            check(struck.find(-1)->isResting);
            check(deepest < (isPier ? deepestInPiers : deepestInWalls));
        }
};

double squareMetresOfRoad(const World::Ring& ring)
{
    constexpr auto step = 0.25f;
    static const auto ground =
        Movement::GroundLevels {World::TileArchive::embedded().loadAll()};

    auto bounds = Movement::PlanBounds::of(ring);
    auto numSquares = 0;

    for (auto x = bounds.lowest.x; x < bounds.highest.x; x += step)
        for (auto z = bounds.lowest.z; z < bounds.highest.z; z += step)
            if (Movement::isInside(ring, {x, z}))
            {
                auto found = ground.levelAt({x, z});
                numSquares +=
                    found && found->surface == (int) World::Surface::Asphalt;
            }

    return numSquares * step * step;
}

auto tRoads = test("DrivingAtLandmarks/onlyFourStandOnARoad") = []
{
    auto standing = std::map<std::string, double> {};

    for (auto& landmark: Landmarks::allLandmarks())
        for (auto& local: landmark.streetWalls)
        {
            auto ring = World::Ring {};

            for (auto corner: local)
                ring.add(landmark.frame.toWorld(corner));

            if (auto area = squareMetresOfRoad(ring); area > 1.0)
                standing[landmark.name] += area;
        }

    for (auto& [name, area]: standing)
        LOG(name, " stands on ", area, " square metres of road");

    // The museum stands on the two carriage drives of its own block.
    check(standing.size() == 4);
    check(standing.contains("15 Hudson Yards"));
    check(standing.contains("American Museum of Natural History"));
    check(standing.contains("Grand Central Terminal"));
    check(standing.contains("Madison Square Garden"));
};

auto tLanes = test("DrivingAtLandmarks/noTrafficLaneIsBlocked") = []
{
    constexpr auto step = 0.5;
    constexpr auto reach = 3.f;

    auto walls = Landmarks::allStreetWalls();
    auto piers = City::solidPostsOf({}, {}, walls);
    auto& footprints = city()->getWorld().getFootprints();
    auto& graph = city()->getRoadGraph();
    auto numNear = 0;

    auto allBounds = eacp::Vector<Movement::PlanBounds> {};

    for (auto& ring: walls)
        allBounds.add(Movement::PlanBounds::of(ring));

    for (auto road = 0; road < graph.getRoads().size(); ++road)
        for (auto distance = 0.0; distance < graph[road].length; distance += step)
        {
            auto [position, direction] = graph.poseAt({road, distance});
            auto isNear = std::ranges::any_of(
                allBounds,
                [&](auto& bounds) { return bounds.contains(position, reach); });

            if (!isNear)
                continue;

            ++numNear;
            auto car = Car {.x = position.x,
                            .z = position.z,
                            .yaw = std::atan2(direction.x, -direction.z)};
            check(!piers.overlap(Movement::bodyOf(car)));

            for (auto point: Movement::sampledPoints(car.pose()))
                check(!footprints.blocksRoadAt(point.rounded()));
        }

    LOG(piers.size(), " posts fill the piers, ", numNear, " places on lanes nearby");
    check(numNear > 0);
};
} // namespace DrivingAtLandmarksTests
