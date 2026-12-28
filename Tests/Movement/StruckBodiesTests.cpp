#include <blendiny/Movement/CarContact.h>
#include <blendiny/Movement/StruckBodies.h>
#include <blendiny/World/Surface.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace nano;

namespace StruckBodiesTests
{
using namespace blendiny;
using namespace blendiny::Movement;

constexpr auto eastwards = std::numbers::pi / 2.0;
constexpr auto frameSeconds = 1.0 / 60.0;

// East of the terrain's grid, where its height is 0.
constexpr auto west = 4000.0;

// Paved for 160 m each way, except for a road between z = 60 and z = 72. There is a
// building east of x = 120.
const CollisionWorld& street()
{
    static const auto world = []
    {
        auto band = [](float left, float top, float right, float bottom)
        {
            return World::Ring {
                {left, top}, {right, top}, {right, bottom}, {left, bottom}};
        };

        auto tile = World::Tile {};
        tile.key = {25, 0};

        auto addLayer = [&](World::Surface surface, const World::Ring& ring)
        {
            auto& layer = tile.ground.create();
            layer.surface = (int) surface;
            layer.points = ring;
            layer.triangleIndices = {0, 2, 1, 0, 3, 2};
        };

        addLayer(World::Surface::Flags, band(0.f, 0.f, 160.f, 60.f));
        addLayer(World::Surface::Asphalt, band(0.f, 60.f, 160.f, 72.f));
        addLayer(World::Surface::Flags, band(0.f, 72.f, 160.f, 160.f));

        auto building = World::Building {};
        building.outline =
            band((float) west + 120.f, 0.f, (float) west + 160.f, 50.f);
        auto buildings = eacp::Vector<World::Building> {building};

        return CollisionWorld {GroundLevels {eacp::Vector<World::Tile> {tile}},
                               Footprints {{}, buildings},
                               World::Terrain::embedded()};
    }();

    return world;
}

Body carAt(int id, double x, double z, double yaw, double mass = 1490.0)
{
    auto body = Body::box({west + x, z, yaw}, 2.36, 0.94, mass);
    body.id = id;
    return body;
}

void setSpeed(Body& body, double speed)
{
    body.velocity = {speed * std::sin(body.pose.yaw),
                     -speed * std::cos(body.pose.yaw)};
}

double speedOf(const Body& body)
{
    return std::hypot(body.velocity.x, body.velocity.z);
}

double deepestOverlap(const StruckBodies& bodies)
{
    auto deepest = 0.0;

    for (auto& a: bodies)
        for (auto& b: bodies)
            if (a.body.id < b.body.id)
                if (auto contact = contactBetween(a.body, b.body))
                    deepest = std::max(deepest, contact->depth);

    return deepest;
}

bool isAllAtRest(const StruckBodies& bodies)
{
    return std::ranges::all_of(
        bodies, [](const StruckBody& struck) { return struck.isResting; });
}

// Removes those that became struck, as the traffic does.
void advance(StruckBodies& bodies,
             eacp::Vector<Body>& others,
             double seconds,
             const std::optional<Body>& playerCar = {})
{
    bodies.advance(street(), std::span {others}, playerCar, seconds);
    others.eraseIf([&](const Body& other)
                   { return bodies.find(other.id) != nullptr; });
}

auto tMomentum = test("StruckBodies/passOnTheirMomentum") = []
{
    constexpr auto speed = 10.0;

    for (auto [z, massOfOther]: {std::pair {66.0, 1490.0},
                                 std::pair {66.9, 1490.0},
                                 std::pair {65.4, 4800.0}})
    {
        auto bodies = StruckBodies {};
        auto hitting = carAt(-1, 40.0, 66.0, eastwards);
        setSpeed(hitting, speed);
        bodies.strike(hitting);

        auto others = eacp::Vector<Body> {
            carAt(-2, 40.0 + 2.0 * 2.36 + 0.05, z, eastwards, massOfOther)};
        advance(bodies, others, 1.0 / 90.0);
        check(others.empty() && bodies.end() - bodies.begin() == 2);

        auto momentum = 0.0;

        for (auto& struck: bodies)
            momentum += struck.body.mass * struck.body.velocity.x;

        // The tyres of the first car take a little.
        check(std::abs(momentum - speed * 1490.0) < 0.01 * speed * 1490.0);
        check(bodies.find(-2)->body.velocity.x
              > 0.45 * speed * 1490.0 / massOfOther);
        check(bodies.find(-1)->body.velocity.x < bodies.find(-2)->body.velocity.x
              || massOfOther > 1490.0);
    }
};

auto tPile = test("StruckBodies/aPileOfFiveSettles") = []
{
    for (auto framesPerSecond: {15.0, 60.0, 144.0})
    {
        auto bodies = StruckBodies {};
        auto hitting = carAt(-1, 20.0, 66.0, eastwards + 0.05);
        setSpeed(hitting, 17.0);
        bodies.strike(hitting);

        auto others = eacp::Vector<Body> {};

        for (auto index = 1; index < 5; ++index)
            others.add(carAt(-1 - index,
                             20.0 + 5.6 * index,
                             66.0 + 0.3 * (index % 2),
                             eastwards));

        auto fastest = 0.0;
        auto deepest = 0.0;
        auto secondsToRest = 0.0;

        for (auto frame = 0; frame < 8.0 * framesPerSecond; ++frame)
        {
            advance(bodies, others, 1.0 / framesPerSecond);
            deepest = std::max(deepest, deepestOverlap(bodies));

            for (auto& struck: bodies)
                fastest = std::max(fastest, speedOf(struck.body));

            if (!isAllAtRest(bodies))
                secondsToRest = (frame + 1) / framesPerSecond;
        }

        eacp::LOG("Five at rest after ", secondsToRest, " s, overlap ", deepest);
        check(others.empty());
        check(isAllAtRest(bodies));
        check(secondsToRest < 5.0);
        check(fastest <= 17.0);
        check(deepest < 0.03);
        check(deepestOverlap(bodies) == 0.0);
    }
};

auto tWall = test("StruckBodies/stopAtKerbsAndWalls") = []
{
    auto random = std::minstd_rand {3};
    auto any = std::uniform_real_distribution {-1.0, 1.0};

    for (auto count = 0; count < 60; ++count)
    {
        auto startsOnRoad = count % 2 == 0;
        auto body = startsOnRoad
                        ? carAt(-1, 60.0, 66.0, eastwards + 0.6 * any(random))
                        : carAt(-1, 108.0, 25.0, eastwards + any(random));
        body.velocity = {15.0 * any(random), 15.0 * any(random)};
        body.spin = 2.8 * any(random);

        auto bodies = StruckBodies {};
        bodies.strike(body);
        auto others = eacp::Vector<Body> {};
        auto speed = speedOf(body);

        for (auto frame = 0; frame < 480; ++frame)
        {
            advance(bodies, others, frameSeconds);
            auto& pose = bodies.find(-1)->body.pose;
            auto middle = PlanVector {pose.x, pose.z}.rounded();

            check(startsOnRoad ? street().isRoad(middle)
                               : street().canDrive(middle));
            check(speedOf(bodies.find(-1)->body) < speed + 0.8);
        }

        check(isAllAtRest(bodies));
    }
};

auto tPlayer = test("StruckBodies/neverEnterThePlayersCar") = []
{
    auto random = std::minstd_rand {11};
    auto any = std::uniform_real_distribution {-1.0, 1.0};
    auto player = bodyOf(Car {.x = west + 60.0, .z = 66.0, .yaw = 0.4});
    auto numTouches = 0;

    for (auto count = 0; count < 200; ++count)
    {
        auto bodies = StruckBodies {};
        auto others = eacp::Vector<Body> {};

        for (auto index = 0; index < 4; ++index)
        {
            auto body = carAt(-1 - index,
                              60.0 + (index % 2 == 0 ? -9.0 : 9.0) + any(random),
                              66.0 + (index < 2 ? -3.0 : 3.0),
                              eastwards + 0.3 * any(random));
            body.velocity = {15.0 * any(random), 6.0 * any(random)};
            body.spin = 2.8 * any(random);
            bodies.strike(body);
        }

        for (auto frame = 0; frame < 240; ++frame)
        {
            advance(bodies, others, frameSeconds, player);
            check(deepestOverlap(bodies) < 0.0021);

            for (auto& struck: bodies)
            {
                check(!contactBetween(struck.body, player));
                auto near = struck.body;
                near.halfLength += 0.01;
                near.halfWidth += 0.01;
                numTouches += contactBetween(near, player).has_value();
            }
        }
    }

    check(numTouches > 100);
};

auto tFixed = test("StruckBodies/stopAtPolesAndParkedCars") = []
{
    auto random = std::minstd_rand {17};
    auto any = std::uniform_real_distribution {-1.0, 1.0};
    auto parked = carAt(1, 46.0, 66.0, eastwards);
    parked.mass = parked.yawInertia = Body::unmovable;
    auto world = street();
    auto parkedBodies = eacp::Vector<Body> {parked};
    world.setParkedBodies(ParkedBodies {parkedBodies});
    world.setPosts(Posts {eacp::Vector<Post> {{{west + 34.0, 66.0}, 0.15}}});
    auto numStopped = 0;

    for (auto count = 0; count < 100; ++count)
    {
        auto body = carAt(-1, 40.0, 66.0 + 0.5 * any(random), any(random));
        body.velocity = {15.0 * any(random), 2.0 * any(random)};
        auto speed = speedOf(body);
        auto bodies = StruckBodies {};
        bodies.strike(body);

        for (auto frame = 0; frame < 360; ++frame)
        {
            bodies.advance(world, {}, {}, frameSeconds);
            auto& now = bodies.find(-1)->body;
            check(!world.getPosts().overlap(now));
            check(!world.getParkedBodies().overlap(now));
            check(speedOf(now) < speed + 0.8);
        }

        auto& end = *bodies.find(-1);
        check(end.isResting);
        numStopped += end.body.pose.x > west + 34.0 && end.body.pose.x < west + 46.0;
    }

    check(numStopped > 60);
};

auto tParked = test("StruckBodies/passTheirMomentumOnToParkedCars") = []
{
    for (auto framesPerSecond: {15.0, 60.0})
    {
        auto row = eacp::Vector<Body> {};

        for (auto index = 0; index < 4; ++index)
            row.add(carAt(1 + index, 45.0 + 5.2 * index, 66.0, eastwards)).isParked =
                true;

        auto world = street();
        world.setParkedBodies(ParkedBodies {row});
        world.getParkedBodies().letThemMove();

        auto hitting = carAt(-1, 40.0, 66.0, eastwards);
        setSpeed(hitting, 16.0);
        auto bodies = StruckBodies {};
        bodies.strike(hitting);
        auto momentum = 16.0 * hitting.mass;

        for (auto frame = 0; frame < 6.0 * framesPerSecond; ++frame)
        {
            bodies.advance(world, {}, {}, 1.0 / framesPerSecond);
            auto momentumNow = 0.0;

            for (auto& struck: bodies)
            {
                momentumNow += struck.body.mass * struck.body.velocity.x;

                if (struck.body.isParked)
                    world.getParkedBodies().move(struck.body);
            }

            check(momentumNow <= momentum + 1.0);
            check(deepestOverlap(bodies) < 0.03);
            momentum = momentumNow;
        }

        check(isAllAtRest(bodies));
        check(world.getParkedBodies().getMoved().size() >= 2);
        check(!world.getParkedBodies().overlap(bodies.find(-1)->body));
    }
};

auto tBus = test("StruckBodies/aBusOnlyGainsSpeedAlongItsLane") = []
{
    auto bodies = StruckBodies {};
    auto hitting = carAt(-1, 40.0, 66.0, eastwards);
    setSpeed(hitting, 12.0);
    bodies.strike(hitting);

    auto bus = carAt(-2, 46.0, 66.5, eastwards, 4800.0);
    bus.keepsLane = true;
    auto others = eacp::Vector<Body> {bus};

    for (auto frame = 0; frame < 60; ++frame)
        advance(bodies, others, frameSeconds);

    check(others.size() == 1);
    check(others[0].velocity.x > 1.0 && std::abs(others[0].velocity.z) < 1e-9);
    check(others[0].spin == 0.0);
    check(!contactBetween(bodies.find(-1)->body, others[0]));
};

auto tLightTouch = test("StruckBodies/aLightTouchMovesNothingElse") = []
{
    auto bodies = StruckBodies {};
    auto hitting = carAt(-1, 40.0, 66.0, eastwards);
    setSpeed(hitting, 0.55);
    bodies.strike(hitting);
    auto others = eacp::Vector<Body> {carAt(-2, 44.76, 66.0, eastwards)};

    for (auto frame = 0; frame < 120; ++frame)
        advance(bodies, others, frameSeconds);

    check(others.size() == 1);
    check(isAllAtRest(bodies));
};

auto tWedged = test("StruckBodies/oneSteeringBetweenTwoStopsWhereItFits") = []
{
    auto world = street();
    auto funnel = eacp::Vector<Body> {carAt(1, 40.0, 64.3, eastwards + 0.15),
                                      carAt(2, 40.0, 67.7, eastwards - 0.15)};

    for (auto& side: funnel)
        side.mass = side.yawInertia = Body::unmovable;

    world.setParkedBodies(ParkedBodies {funnel});

    auto bodies = StruckBodies {};
    auto body = carAt(-1, 34.5, 66.0, eastwards);
    body.velocity.x = 1.0;
    bodies.strike(body);
    auto deepest = 0.0;
    auto fastestHeld = 0.0;
    auto numFramesHeld = 0;

    for (auto frame = 0; frame < 600; ++frame)
    {
        auto& struck = *bodies.find(-1);
        struck.lane = LaneTarget {{struck.body.pose.x, 66.0, eastwards}, 8.0};
        auto before = struck.body.pose;
        bodies.advance(world, {}, {}, frameSeconds);

        auto& after = bodies.find(-1)->body;

        if (after.pose.x == before.x && after.pose.z == before.z)
        {
            ++numFramesHeld;
            fastestHeld = std::max(fastestHeld, speedOf(after));
        }

        for (auto& side: funnel)
            if (auto contact = contactBetween(bodies.find(-1)->body, side))
                deepest = std::max(deepest, contact->depth);
    }

    eacp::LOG("Wedged at x = ",
              bodies.find(-1)->body.pose.x - west,
              ", overlap ",
              deepest,
              ", held for ",
              numFramesHeld,
              " frames at up to ",
              fastestHeld,
              " m/s");
    check(numFramesHeld > 50);
    check(fastestHeld == 0.0);
    check(deepest < 0.0021);
    check(bodies.find(-1)->body.pose.x < west + 40.0);
    check(bodies.find(-1)->secondsStuck > 2.0);
};

auto tOverlappingRow = test("StruckBodies/aRowThatStartsOverlappedComesApart") = []
{
    constexpr auto overlap = 0.05;
    constexpr auto spacing = 2.0 * 2.36 - overlap;

    for (auto numBodies: {4, 6, 9})
        for (auto isWallFirst: {true, false})
        {
            auto wall = carAt(1, 40.0, 66.0, eastwards);
            wall.mass = wall.yawInertia = Body::unmovable;
            auto fixed = eacp::Vector<Body> {wall};
            auto world = street();
            world.setParkedBodies(ParkedBodies {fixed});

            auto bodies = StruckBodies {};

            for (auto index = 0; index < numBodies; ++index)
            {
                auto place = isWallFirst ? index + 1 : numBodies - index;
                bodies.strike(
                    carAt(-1 - index, 40.0 + spacing * place, 66.0, eastwards));
            }

            auto deepest = [&]
            {
                auto result = deepestOverlap(bodies);

                for (auto& struck: bodies)
                    if (auto contact = contactBetween(struck.body, wall))
                        result = std::max(result, contact->depth);

                return result;
            };

            auto framesToClear = 0;
            auto worst = 0.0;

            for (auto frame = 1; frame <= 240; ++frame)
            {
                bodies.advance(world, {}, {}, frameSeconds);
                worst = std::max(worst, deepest());

                if (deepest() > 0.0021)
                    framesToClear = frame + 1;
            }

            eacp::LOG(numBodies,
                      " overlapping bodies are clear after ",
                      framesToClear,
                      " frames, overlap ",
                      deepest(),
                      ", at most ",
                      worst);
            check(deepest() < 0.0021);
            check(worst < 2.0 * overlap);
            check(isAllAtRest(bodies));
        }
};

auto tLane = test("StruckBodies/steerBackToTheLane") = []
{
    auto random = std::minstd_rand {5};
    auto any = std::uniform_real_distribution {-1.0, 1.0};
    auto slowest = 0.0;

    for (auto count = 0; count < 100; ++count)
    {
        auto body = carAt(-1, 20.0, 66.0, eastwards);
        body.velocity = {8.0 + 6.0 * any(random), 5.0 * any(random)};
        body.spin = 2.5 * any(random);
        auto bodies = StruckBodies {};
        bodies.strike(body);
        auto others = eacp::Vector<Body> {};
        auto seconds = 0.0;

        while (seconds < 20.0 && !bodies.find(-1)->isBackInLane)
        {
            auto& struck = *bodies.find(-1);
            struck.lane = LaneTarget {{struck.body.pose.x, 66.0, eastwards}, 8.0};
            auto speedBefore = speedOf(struck.body);
            advance(bodies, others, frameSeconds);
            seconds += frameSeconds;
            check(speedOf(bodies.find(-1)->body) < speedBefore + 0.8);
        }

        slowest = std::max(slowest, seconds);
    }

    eacp::LOG("Back in the lane after at most ", slowest, " s");
    check(slowest < 10.0);
};

// Road everywhere but south of z = 62, where a kerb slants away to the east. It
// is at x = 40 on the line z = 60.
CollisionWorld slantingKerb(float eastPerMetreSouth)
{
    constexpr auto top = 62.f;
    constexpr auto bottom = 160.f;

    auto kerbAt = [&](float z) { return 40.f + eastPerMetreSouth * (z - 60.f); };

    auto tile = World::Tile {};
    tile.key = {25, 0};

    auto addLayer = [&](World::Surface surface, const World::Ring& ring)
    {
        auto& layer = tile.ground.create();
        layer.surface = (int) surface;
        layer.points = ring;
        layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    };

    addLayer(World::Surface::Asphalt,
             {{0.f, 0.f}, {160.f, 0.f}, {160.f, top}, {0.f, top}});
    addLayer(World::Surface::Asphalt,
             {{kerbAt(top), top},
              {160.f, top},
              {160.f, bottom},
              {kerbAt(bottom), bottom}});
    addLayer(
        World::Surface::Flags,
        {{0.f, top}, {kerbAt(top), top}, {kerbAt(bottom), bottom}, {0.f, bottom}});

    return CollisionWorld {GroundLevels {eacp::Vector<World::Tile> {tile}},
                           Footprints {{}, {}},
                           World::Terrain::embedded()};
}

auto tSlantingKerb = test("StruckBodies/aSlantingKerbDoesNotKeepOneFromItsLane") = []
{
    constexpr auto westwards = -std::numbers::pi / 2.0;
    constexpr auto laneZ = 60.0;

    for (auto eastPerMetreSouth: {0.45f, 0.6f, 0.75f})
    {
        auto world = slantingKerb(eastPerMetreSouth);
        auto body = carAt(-1, 46.8, 66.0, westwards);
        body.velocity.x = -0.5;
        auto bodies = StruckBodies {};
        bodies.strike(body);
        auto seconds = 0.0;
        auto longestJump = 0.0;
        auto isOnRoad = true;

        while (seconds < 20.0 && !bodies.find(-1)->isBackInLane)
        {
            auto& struck = *bodies.find(-1);
            auto before = struck.body;
            struck.lane = LaneTarget {{before.pose.x, laneZ, westwards}, 8.0};
            bodies.advance(world, {}, {}, frameSeconds);
            seconds += frameSeconds;

            auto& after = bodies.find(-1)->body;
            auto moved = std::hypot(after.pose.x - before.pose.x,
                                    after.pose.z - before.pose.z);
            auto fastest = std::max(speedOf(before), speedOf(after));
            longestJump = std::max(longestJump, moved - fastest * frameSeconds);

            for (auto along: {-1.58, 1.58})
                for (auto across: {-0.73, 0.73})
                {
                    auto [sin, cos] = std::pair {std::sin(after.pose.yaw),
                                                 std::cos(after.pose.yaw)};
                    auto wheel =
                        PlanVector {after.pose.x + along * sin + across * cos,
                                    after.pose.z - along * cos + across * sin};
                    isOnRoad &= world.isRoad(wheel.rounded());
                }
        }

        eacp::LOG("Past a kerb that slants by ",
                  eastPerMetreSouth,
                  " after ",
                  seconds,
                  " s, jumped ",
                  longestJump,
                  " m");
        check(seconds < 10.0);
        check(longestJump < 0.03);
        check(isOnRoad);
    }
};
} // namespace StruckBodiesTests
