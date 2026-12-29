#include <blendiny/View/Flight.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

using namespace nano;

namespace FlightTests
{
using namespace blendiny;
using eacp::Maths::nearlyEqual;
using eacp::Maths::radians;
using View::Flight;
using View::FlightInput;
using View::FlyingCamera;
using View::Vec3;

constexpr auto forward = Vec3 {0.f, 0.f, 1.f};
constexpr auto up = Vec3 {0.f, 1.f, 0.f};
constexpr auto down = Vec3 {0.f, -1.f, 0.f};
constexpr auto frameSeconds = 1.f / 60.f;
constexpr auto tolerance = 0.005f;

FlyingCamera cameraAt(const Vec3& position, float yaw = 0.f, float pitch = 0.f)
{
    auto camera = FlyingCamera {};
    camera.setPosition(position);
    camera.setDirection(yaw, pitch);
    return camera;
}

const World::Terrain& terrain()
{
    static const auto shared = World::Terrain::embedded();
    return shared;
}

// In one second from 10 m above the sea, where the speed is 12.9 m/s.
Vec3 movedBy(const Vec3& move, float yaw = 0.f, float pitch = 0.f)
{
    constexpr auto start = Vec3 {0.f, 10.f, 0.f};
    auto camera = cameraAt(start, yaw, pitch);
    Flight {}.update(camera, {.move = move, .seconds = 1.f}, nullptr);
    return camera.getPosition() - start;
}

void fly(Flight& flight,
         FlyingCamera& camera,
         FlightInput input,
         float seconds,
         const World::Terrain* ground = nullptr)
{
    input.seconds = frameSeconds;

    for (auto frame = 0; frame < std::lround(seconds / frameSeconds); ++frame)
        flight.update(camera, input, ground);
}

float steadySpeedAt(float height, bool fast)
{
    auto camera = cameraAt({0.f, height, 0.f});
    auto flight = Flight {};
    fly(flight, camera, {.move = forward, .fast = fast}, 2.f);

    auto start = camera.getPosition().z;
    fly(flight, camera, {.move = forward, .fast = fast}, 1.f);
    return start - camera.getPosition().z;
}

auto tSpeedByHeight = test("Flight/isFasterTheHigherItIs") = []
{
    check(nearlyEqual(steadySpeedAt(10.f, false), 12.9f, tolerance));
    check(nearlyEqual(steadySpeedAt(100.f, false), 30.f, tolerance));
    check(nearlyEqual(steadySpeedAt(400.f, false), 87.f, tolerance));
    check(nearlyEqual(steadySpeedAt(1000.f, false), 93.f, tolerance));
};

auto tBoost = test("Flight/shiftAddsTheSameSpeedAtEveryHeight") = []
{
    check(nearlyEqual(steadySpeedAt(10.f, true), 158.9f, 0.05f));
    check(nearlyEqual(steadySpeedAt(100.f, true), 176.f, 0.05f));
    check(nearlyEqual(steadySpeedAt(400.f, true), 233.f, 0.05f));
    check(nearlyEqual(steadySpeedAt(1000.f, true), 239.f, 0.05f));
};

auto tBoostEases = test("Flight/shiftSpeedsUpAndSlowsDownSmoothly") = []
{
    auto camera = cameraAt({0.f, 10.f, 0.f});
    auto flight = Flight {};
    auto speedAfterAFrame = [&](bool fast)
    {
        auto start = camera.getPosition().z;
        flight.update(
            camera, {.move = forward, .fast = fast, .seconds = 1.f / 12.f}, nullptr);
        return (start - camera.getPosition().z) * 12.f;
    };

    auto afterOneFrame = 1.f - std::exp(-1.f);
    check(nearlyEqual(
        speedAfterAFrame(true), 12.9f + 146.f * afterOneFrame, tolerance));
    check(nearlyEqual(speedAfterAFrame(false),
                      12.9f + 146.f * afterOneFrame * std::exp(-1.f),
                      tolerance));
};

auto tGround = test("Flight/measuresItsHeightFromTheGroundBelow") = []
{
    auto ground = terrain().heightAt({0.f, 0.f});
    check(ground > 6.f);

    auto camera = cameraAt({0.f, ground + 100.f, 0.f});
    Flight {}.update(camera, {.move = up, .seconds = 0.1f}, &terrain());
    check(nearlyEqual(camera.getPosition().y, ground + 103.f, tolerance));
};

auto tAxes = test("Flight/movesOverTheMapWhateverThePitch") = []
{
    auto turnedRight = radians(90.f);

    check(nearlyEqual(movedBy(forward), Vec3 {0.f, 0.f, -12.9f}, tolerance));
    check(nearlyEqual(movedBy({1.f, 0.f, 0.f}), Vec3 {12.9f, 0.f, 0.f}, tolerance));
    check(nearlyEqual(
        movedBy(forward, turnedRight), Vec3 {12.9f, 0.f, 0.f}, tolerance));
    check(nearlyEqual(
        movedBy({1.f, 0.f, 0.f}, turnedRight), Vec3 {0.f, 0.f, 12.9f}, tolerance));

    auto lookingDown = radians(-80.f);
    check(nearlyEqual(
        movedBy(forward, 0.f, lookingDown), Vec3 {0.f, 0.f, -12.9f}, tolerance));
    check(nearlyEqual(
        movedBy(up, 0.f, lookingDown), Vec3 {0.f, 12.9f, 0.f}, tolerance));
};

auto tDiagonals = test("Flight/diagonalsAreNoFasterButClimbingIsSeparate") = []
{
    auto move = movedBy({1.f, 1.f, 1.f});

    check(nearlyEqual(std::hypot(move.x, move.z), 12.9f, tolerance));
    check(nearlyEqual(move.y, 12.9f, tolerance));
    check(nearlyEqual(movedBy({0.5f, 0.f, 0.f}).x, 6.45f, tolerance));
};

auto tLimits = test("Flight/staysAboveTheGroundAndWithinTheCity") = []
{
    auto after = [](const Vec3& start, const Vec3& move, float yaw = 0.f)
    {
        auto camera = cameraAt(start, yaw);
        auto flight = Flight {};
        fly(flight, camera, {.move = move, .fast = true}, 2.f, &terrain());
        return camera.getPosition();
    };

    auto ground = terrain().heightAt({0.f, -73.2f});
    auto lowest = after({0.f, 50.f, -73.2f}, down);
    check(nearlyEqual(lowest.y, ground + 1.4f, tolerance));

    check(after({0.f, 2290.f, 0.f}, up).y == 2300.f);
    check(after({0.f, 100.f, -22300.f}, forward).z == -22400.f);
    check(after({0.f, 100.f, 11000.f}, {0.f, 0.f, -1.f}).z == 11100.f);
    check(after({5400.f, 100.f, 0.f}, {1.f, 0.f, 0.f}).x == 5500.f);
    check(after({-6300.f, 100.f, 0.f}, {-1.f, 0.f, 0.f}).x == -6400.f);
};

auto tTakeOff = test("Flight/takesOffToAViewOverTheCity") = []
{
    auto camera = cameraAt({0.f, 8.f, 0.f}, 0.f, 0.2f);
    auto flight = Flight {};
    flight.takeOff(camera, nullptr);

    fly(flight, camera, {}, 0.47f);
    check(nearlyEqual(camera.getPosition().y, 60.f, 1.f));
    check(nearlyEqual(camera.getPitch(), -0.13f, 0.01f));

    fly(flight, camera, {}, 1.f);
    check(nearlyEqual(camera.getPosition().y, 112.f, tolerance));
    check(nearlyEqual(camera.getPitch(), -0.46f, tolerance));
    check(camera.getPosition().x == 0.f && camera.getPosition().z == 0.f);
};

auto tHighTakeOff = test("Flight/aTakeOffAlwaysClimbsAndNeverLooksUp") = []
{
    auto camera = cameraAt({0.f, 300.f, 0.f}, 0.f, -1.f);
    auto flight = Flight {};
    flight.takeOff(camera, nullptr);
    fly(flight, camera, {}, 1.f);

    check(nearlyEqual(camera.getPosition().y, 302.f, tolerance));
    check(nearlyEqual(camera.getPitch(), -1.f, tolerance));
};

auto tInterrupted = test("Flight/lookingOrGoingDownInterruptsTheTakeOff") = []
{
    auto camera = cameraAt({0.f, 8.f, 0.f}, 0.f, 0.2f);
    auto flight = Flight {};
    flight.takeOff(camera, nullptr);
    flight.keepPitch();
    fly(flight, camera, {}, 0.47f);
    check(nearlyEqual(camera.getPitch(), 0.2f, tolerance));

    auto height = camera.getPosition().y;
    check(height > 50.f);

    fly(flight, camera, {.move = down}, 0.2f);
    fly(flight, camera, {}, 1.f);
    check(camera.getPosition().y < height);
};
} // namespace FlightTests
