#include <blendiny/Movement/Walker.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;

namespace WalkerTests
{
using namespace blendiny;
using namespace blendiny::Movement;
using eacp::Maths::nearlyEqual;
using World::PointXZ;

using Buildings = eacp::Vector<World::Building>;

constexpr auto pi = std::numbers::pi;
constexpr auto usualRate = 60;
constexpr auto fineRate = 240;

constexpr auto jumpSpeed = 4.36;
constexpr auto gravity = 14.4;
constexpr auto jumpSeconds = 2.0 * jumpSpeed / gravity;
constexpr auto jumpHeight = jumpSpeed * jumpSpeed / (2.0 * gravity);
constexpr auto kerbHeight = 0.145;

constexpr auto forward = WalkerInput {.forward = 1.0};
constexpr auto runForward = WalkerInput {.forward = 1.0, .run = 1.0};

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = World::TileKey {25, 0};
constexpr auto flatEast = 4000.0;

PointXZ onFlat(float x, float z)
{
    return {(float) flatEast + x, z};
}

PlanVector startOnFlat(double x, double z)
{
    return {flatEast + x, z};
}

bool isWithin2Percent(double value, double expected)
{
    return nearlyEqual(value, expected, 0.02 * std::abs(expected));
}

double distanceBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

World::Ring rectangle(PointXZ lowest, PointXZ highest)
{
    return {lowest, {highest.x, lowest.z}, highest, {lowest.x, highest.z}};
}

World::GroundLayer
    groundRectangle(World::Surface surface, PointXZ lowest, PointXZ highest)
{
    auto layer = World::GroundLayer {};
    layer.surface = (int) surface;
    layer.points = rectangle(lowest, highest);
    layer.triangleIndices = {0, 2, 1, 0, 3, 2};
    return layer;
}

// Pavement, with road north of z = 20 and water east of x = 150.
CollisionWorld flatWorld(const Buildings& buildings = {})
{
    using enum World::Surface;

    auto tile = World::Tile {};
    tile.key = flatTile;
    tile.ground = {groundRectangle(Asphalt, {0, 0}, {150, 20}),
                   groundRectangle(Flags, {0, 20}, {150, 160}),
                   groundRectangle(Water, {150, 0}, {160, 160})};

    return {GroundLevels {eacp::Vector<World::Tile> {tile}},
            Footprints {{}, buildings},
            World::Terrain::embedded()};
}

const CollisionWorld& openGround()
{
    static const auto world = flatWorld();
    return world;
}

const CollisionWorld& city()
{
    static const auto world = []
    {
        auto tiles = World::TileArchive::embedded().loadAll();
        return CollisionWorld {
            GroundLevels {tiles}, Footprints {tiles}, World::Terrain::embedded()};
    }();

    return world;
}

void walk(Walker& walker,
          const CollisionWorld& world,
          const WalkerInput& input,
          double seconds,
          int framesPerSecond = usualRate)
{
    auto numFrames = std::lround(seconds * framesPerSecond);

    for (auto frame = 0L; frame < numFrames; ++frame)
        walker.update(world, input, 1.0 / framesPerSecond);
}

PlanVector movedInOneSecond(const WalkerInput& input)
{
    auto start = startOnFlat(75, 80);
    auto walker = Walker {openGround(), start};
    walk(walker, openGround(), input, 1.0);

    auto end = walker.getPosition();
    return {end.x - start.x, end.z - start.z};
}

double speedOf(const WalkerInput& input)
{
    auto moved = movedInOneSecond(input);
    return std::hypot(moved.x, moved.z);
}

bool isMove(const WalkerInput& input, double x, double z)
{
    return distanceBetween(movedInOneSecond(input), {x, z}) < 1e-6;
}

struct JumpResult
{
    double height = 0.0;
    double seconds = 0.0;
    double distance = 0.0;
};

JumpResult jumpOnce(WalkerInput takeOff, WalkerInput inTheAir, int framesPerSecond)
{
    auto start = startOnFlat(75, 80);
    auto walker = Walker {openGround(), start};
    auto standingEye = walker.getEyeHeight();
    auto result = JumpResult {};
    auto numFrames = 1;

    takeOff.jump = true;
    walker.update(openGround(), takeOff, 1.0 / framesPerSecond);
    check(walker.isAirborne());

    for (; walker.isAirborne() && numFrames < 2 * framesPerSecond; ++numFrames)
    {
        result.height = std::max(result.height, walker.getEyeHeight() - standingEye);
        walker.update(openGround(), inTheAir, 1.0 / framesPerSecond);
    }

    result.seconds = (double) numFrames / framesPerSecond;
    result.distance = distanceBetween(walker.getPosition(), start);
    return result;
}

int countJumps(Walker& walker, bool held, double seconds)
{
    auto numJumps = 0;

    for (auto frame = 0; frame < (int) (seconds * usualRate); ++frame)
    {
        auto wasAirborne = walker.isAirborne();
        walker.update(openGround(), {.jump = held}, 1.0 / usualRate);
        numJumps += !wasAirborne && walker.isAirborne() ? 1 : 0;
    }

    return numJumps;
}

auto tDirections = test("Walker/movesAlongItsOwnAxes") = []
{
    constexpr auto speed = Walker::walkSpeed;

    check(isMove({}, 0.0, 0.0));
    check(isMove({.forward = 1.0}, 0.0, -speed));
    check(isMove({.right = 1.0}, speed, 0.0));
    check(isMove({.forward = 1.0, .yaw = pi / 2}, speed, 0.0));
    check(isMove({.right = 1.0, .yaw = pi / 2}, 0.0, speed));
};

auto tSpeeds = test("Walker/diagonalsAreNotFasterAndAShortPushIsSlower") = []
{
    auto isSpeed = [](const WalkerInput& input, double expected)
    { return nearlyEqual(speedOf(input), expected, 1e-6); };

    check(isSpeed({.forward = 1.0, .right = 1.0}, 2.25));
    check(isSpeed({.forward = -1.0, .right = 1.0, .run = 1.0}, 5.9));
    check(isSpeed({.forward = 0.6, .right = 0.8}, 2.25));
    check(isSpeed({.forward = 0.3}, 0.675));
    check(isSpeed({.forward = 1.0, .run = 0.5}, 4.075));
};

struct ReferenceWalk
{
    PlanVector start;
    double yaw = 0.0;
    double run = 0.0;
    double seconds = 0.0;
    PlanVector end;
    double eye = 0.0;
};

auto tReference = test("Walker/realWalksEndWhereTheReferenceDoes") = []
{
    constexpr auto tolerance = 0.02;

    auto walks = eacp::Vector<ReferenceWalk> {
        {{-591.257, -7024.59}, 0.0, 0.0, 4, {-591.257, -7033.590}, 27.690},
        {{-605.0, -3804.0}, 0.3, 0.0, 10, {-597.956, -3819.322}, 23.365},
        {{-456.364, -4999.275}, pi / 2, 1.0, 10, {-447.672, -4996.026}, 17.483},
        {{-900.0, -6200.0}, 0.0, 0.0, 40, {-889.721, -6283.634}, 18.782}};

    for (auto& reference: walks)
    {
        auto walker = Walker {city(), reference.start};
        auto input =
            WalkerInput {.forward = 1.0, .run = reference.run, .yaw = reference.yaw};
        walk(walker, city(), input, reference.seconds);

        auto eyeWithoutBob = walker.getFloorHeight() + Walker::eyeAboveFeet;

        check(distanceBetween(walker.getPosition(), reference.end) < tolerance);
        check(nearlyEqual(eyeWithoutBob, reference.eye, tolerance));
    }
};

auto tFrameRate = test("Walker/theFrameRateDoesNotChangeAWalk") = []
{
    for (auto& input: {forward, runForward})
    {
        auto start = PlanVector {-591.257, -7024.59};
        auto slow = Walker {city(), start};
        auto quick = Walker {city(), start};
        walk(slow, city(), input, 4.0, 15);
        walk(quick, city(), input, 4.0, 60);

        check(distanceBetween(slow.getPosition(), start) > 8.9);
        check(distanceBetween(slow.getPosition(), quick.getPosition()) < 0.02);
        check(nearlyEqual(slow.getEyeHeight(), quick.getEyeHeight(), 0.02));
    }
};

auto tKerb = test("Walker/theEyeGlidesOverAKerb") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 20.5)};
    auto largestDrop = 0.0;

    for (auto frame = 0; frame < usualRate; ++frame)
    {
        auto before = walker.getFloorHeight();
        walker.update(openGround(), forward, 1.0 / usualRate);
        largestDrop = std::max(largestDrop, before - walker.getFloorHeight());
    }

    auto firstPortion = 1.0 - std::exp(-18.0 / usualRate);

    check(nearlyEqual(largestDrop, kerbHeight * firstPortion, 1e-4));
    check(nearlyEqual(walker.getFloorHeight(), -kerbHeight, 1e-3));
};

auto tBob = test("Walker/theEyeBobsWithTheDistanceWalked") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 80)};
    auto highest = 0.0;
    auto lowest = 0.0;

    for (auto frame = 0; frame < 2 * usualRate; ++frame)
    {
        walker.update(openGround(), forward, 1.0 / usualRate);

        auto bob = walker.getEyeHeight() - Walker::eyeAboveFeet;
        auto expected = 0.011 * std::sin(4.7 * walker.getDistanceWalked());

        check(nearlyEqual(bob, expected, 1e-6));
        highest = std::max(highest, bob);
        lowest = std::min(lowest, bob);
    }

    check(nearlyEqual(walker.getDistanceWalked(), 4.5, 1e-6));
    check(highest > 0.0105);
    check(lowest < -0.0105);
};

auto tJump = test("Walker/aJumpHasBlendisHeightTimeAndDistance") = []
{
    for (auto framesPerSecond: {usualRate, fineRate})
    {
        auto standing = jumpOnce({}, {}, framesPerSecond);
        auto walking = jumpOnce(forward, forward, framesPerSecond);
        auto running = jumpOnce(runForward, runForward, framesPerSecond);

        for (auto& jump: {standing, walking, running})
        {
            check(isWithin2Percent(jump.height, jumpHeight));
            check(isWithin2Percent(jump.seconds, jumpSeconds));
        }

        check(standing.distance == 0.0);
        check(isWithin2Percent(walking.distance, 2.25 * jumpSeconds));
        check(isWithin2Percent(running.distance, 5.9 * jumpSeconds));
    }

    check(nearlyEqual(jumpHeight, 0.660, 0.001));
    check(nearlyEqual(jumpSeconds, 0.606, 0.001));
};

auto tAirSteering = test("Walker/aJumpKeepsItsMomentumAndSteersALittle") = []
{
    auto speedingUp = 2.25 / 9.6;
    auto pushedLate = 2.25 * (jumpSeconds - speedingUp / 2.0);
    auto letGo = 5.9 / 0.75 * (1.0 - std::exp(-0.75 * jumpSeconds));

    check(isWithin2Percent(jumpOnce({}, forward, fineRate).distance, pushedLate));
    check(isWithin2Percent(jumpOnce(runForward, {}, fineRate).distance, letGo));
};

auto tHeldJump = test("Walker/holdingJumpJumpsOnce") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 80)};

    check(countJumps(walker, true, 3.0) == 1);
    check(countJumps(walker, false, 0.1) == 0);
    check(countJumps(walker, true, 0.1) == 1);
};

auto tPressInTheAir = test("Walker/aPressInTheAirIsForgotten") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 80)};

    check(countJumps(walker, true, 0.1) == 1);
    check(countJumps(walker, false, 0.1) == 0);
    check(countJumps(walker, true, 2.0) == 0);
    check(!walker.isAirborne());
};

auto tEmptyFrame = test("Walker/anEmptyFrameLosesNoPress") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 80)};
    walker.update(openGround(), {.forward = 1.0, .jump = true}, 0.0);

    check(!walker.isAirborne());
    check(walker.getDistanceWalked() == 0.0);
    check(countJumps(walker, true, 0.1) == 1);
};

auto tLanding = test("Walker/theEyeDipsOnLandingThenSettles") = []
{
    constexpr auto deepestPartOfTheDip = 0.0249;

    auto walker = Walker {openGround(), startOnFlat(75, 80)};
    walker.update(openGround(), {.jump = true}, 1.0 / fineRate);
    walk(walker, openGround(), {}, 0.5, fineRate);

    while (walker.isAirborne())
        walker.update(openGround(), {}, 1.0 / fineRate);

    auto lowest = Walker::eyeAboveFeet;

    for (auto frame = 0; frame < fineRate / 5; ++frame)
    {
        walker.update(openGround(), {}, 1.0 / fineRate);
        lowest = std::min(lowest, walker.getEyeHeight());
    }

    check(isWithin2Percent(Walker::eyeAboveFeet - lowest, deepestPartOfTheDip));
    check(nearlyEqual(walker.getEyeHeight(), Walker::eyeAboveFeet, 1e-6));
};

void checkJumpsStaySouthOf(double wallZ,
                           const CollisionWorld& world,
                           PlanVector start,
                           double yaw,
                           int framesPerSecond)
{
    auto walker = Walker {world, start};
    auto numFramesInTheAir = 0;

    for (auto frame = 0; frame < 3 * framesPerSecond; ++frame)
    {
        auto input = runForward;
        input.jump = !walker.isAirborne() && frame % 2 == 0;
        input.yaw = yaw;
        walker.update(world, input, 1.0 / framesPerSecond);

        numFramesInTheAir += walker.isAirborne() ? 1 : 0;
        check(walker.getPosition().z > wallZ);
    }

    check(numFramesInTheAir > framesPerSecond);
}

auto tJumpAtAWall = test("Walker/aJumpAtAWallDoesNotPassIt") = []
{
    auto thinWall = World::Building {};
    thinWall.outline = rectangle(onFlat(20, 60), onFlat(130, 60.2f));
    auto world = flatWorld({thinWall});

    for (auto framesPerSecond: {15, 60, 240})
        for (auto yaw: {-1.2, -0.5, 0.0, 0.5, 1.2})
            for (auto z: {60.5, 61.5, 63.0})
                checkJumpsStaySouthOf(
                    60.2, world, startOnFlat(75, z), yaw, framesPerSecond);
};

auto tJumpAtWater = test("Walker/aJumpDoesNotCrossTheShoreline") = []
{
    auto walker = Walker {openGround(), startOnFlat(148, 80)};
    auto input = runForward;
    input.jump = true;
    input.yaw = pi / 2;
    walk(walker, openGround(), input, 2.0);

    check(walker.getPosition().x > flatEast + 149.8);
    check(walker.getPosition().x < flatEast + 150.001);
    check(!walker.isAirborne());
};

auto tJumpDownAKerb = test("Walker/aJumpOffAKerbLandsOnTheRoad") = []
{
    auto walker = Walker {openGround(), startOnFlat(75, 20.5)};
    auto input = forward;
    input.jump = true;
    auto numFrames = 0;

    for (; numFrames == 0 || walker.isAirborne(); ++numFrames)
        walker.update(openGround(), input, 1.0 / fineRate);

    auto fallSeconds = std::sqrt(2.0 * (jumpHeight + kerbHeight) / gravity);
    auto expectedSeconds = jumpSpeed / gravity + fallSeconds;

    check(isWithin2Percent((double) numFrames / fineRate, expectedSeconds));
    check(nearlyEqual(walker.getFloorHeight(), -kerbHeight, 1e-6));
};
} // namespace WalkerTests
