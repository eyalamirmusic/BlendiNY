#include <blendiny/View/FlyingCamera.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

using namespace nano;
using namespace blendiny::View;

namespace FlyingCameraTests
{
using eacp::Maths::nearlyEqual;
using eacp::Maths::radians;
using eacp::Maths::transformPoint;

constexpr auto aspectRatio = 16.f / 9.f;
constexpr auto millimetre = 0.001f;
constexpr auto screenTolerance = 0.0001f;

FlyingCamera levelCameraAt(const Vec3& position)
{
    auto camera = FlyingCamera {};
    camera.setPosition(position);
    camera.setDirection(0.f, 0.f);
    return camera;
}

Vec3 project(const FlyingCamera& camera, const Vec3& point)
{
    return transformPoint(camera.getViewProjection(aspectRatio), point);
}

Vec3 movedBy(const Vec3& move, float yaw = 0.f, float pitch = 0.f)
{
    auto camera = levelCameraAt({});
    camera.setDirection(yaw, pitch);
    camera.setSpeed(10.f);
    camera.update({.move = move, .seconds = 1.f});
    return camera.getPosition();
}

auto tStart = test("FlyingCamera/startsAboveSohoLookingUptownAndDown") = []
{
    auto camera = FlyingCamera {};
    auto forward = camera.getForward();

    check(camera.getPosition() == Vec3 {0.f, 250.f, 600.f});
    check(nearlyEqual(forward.x, 0.f));
    check(forward.y < -0.1f && forward.y > -0.4f);
    check(forward.z < -0.9f);
};

auto tCentre = test("FlyingCamera/aPointAheadLandsInTheCentre") = []
{
    auto camera = FlyingCamera {};
    camera.setPosition({-5000.f, 30.f, -11000.f});
    camera.setDirection(radians(130.f), radians(-35.f));

    auto ahead = camera.getPosition() + camera.getForward() * 100.f;
    auto projected = project(camera, ahead);

    check(nearlyEqual(projected.xy(), Vec2 {}, screenTolerance));
    check(projected.z > 0.f && projected.z < 1.f);
};

auto tNotMirrored = test("FlyingCamera/plusXIsRightAndUpIsUpLookingUptown") = []
{
    auto camera = levelCameraAt({0.f, 100.f, 0.f});

    auto right = project(camera, {10.f, 100.f, -50.f});
    check(right.x > 0.01f);
    check(nearlyEqual(right.y, 0.f));

    auto above = project(camera, {0.f, 110.f, -50.f});
    check(above.y > 0.01f);
    check(nearlyEqual(above.x, 0.f));
};

auto tFieldOfView = test("FlyingCamera/theFieldOfViewIsVertical") = []
{
    auto camera = levelCameraAt({});
    auto halfHeight = 100.f * std::tan(radians(32.5f));
    auto corner = project(camera, {halfHeight * aspectRatio, halfHeight, -100.f});

    check(nearlyEqual(corner.xy(), Vec2 {1.f, 1.f}, screenTolerance));
};

auto tDepth = test("FlyingCamera/nearerPointsHaveGreaterDepth") = []
{
    auto camera = levelCameraAt({});
    auto depthAt = [&](float metres)
    { return project(camera, {0.f, 0.f, -metres}).z; };

    check(nearlyEqual(depthAt(0.09f), 1.f));
    check(depthAt(1.f) > depthAt(2.f));
    check(depthAt(1000.f) > depthAt(1001.f));
    check(depthAt(24000.f) > depthAt(24010.f));
    check(depthAt(100000.f) > 0.f);
};

auto tLook = test("FlyingCamera/theViewTurnsWithThePointer") = []
{
    auto camera = levelCameraAt({});
    camera.update({.look = {100.f, 0.f}});
    check(camera.getForward().x > 0.f);
    check(nearlyEqual(camera.getForward().y, 0.f));

    camera = levelCameraAt({});
    camera.update({.look = {0.f, 100.f}});
    check(camera.getForward().y < 0.f);
    check(nearlyEqual(camera.getForward().x, 0.f));
};

auto tPitch = test("FlyingCamera/pitchStopsShortOfVertical") = []
{
    auto camera = levelCameraAt({});

    camera.update({.look = {0.f, -100000.f}});
    check(nearlyEqual(camera.getPitch(), radians(89.f)));
    check(nearlyEqual(camera.getView().linearDeterminant(), 1.f, 0.0001f));

    camera.update({.look = {0.f, 200000.f}});
    check(nearlyEqual(camera.getPitch(), radians(-89.f)));
    check(nearlyEqual(camera.getView().linearDeterminant(), 1.f, 0.0001f));
};

auto tMovement = test("FlyingCamera/movesAlongTheViewsAxes") = []
{
    check(nearlyEqual(movedBy({0.f, 0.f, 1.f}), Vec3 {0.f, 0.f, -10.f}));
    check(nearlyEqual(movedBy({1.f, 0.f, 0.f}), Vec3 {10.f, 0.f, 0.f}));
    check(nearlyEqual(movedBy({0.f, 1.f, 0.f}), Vec3 {0.f, 10.f, 0.f}));

    auto turnedRight = radians(90.f);
    check(nearlyEqual(
        movedBy({0.f, 0.f, 1.f}, turnedRight), Vec3 {10.f, 0.f, 0.f}, millimetre));
    check(nearlyEqual(
        movedBy({1.f, 0.f, 0.f}, turnedRight), Vec3 {0.f, 0.f, 10.f}, millimetre));

    auto climb = movedBy({0.f, 0.f, 1.f}, 0.f, radians(30.f));
    check(nearlyEqual(climb.y, 5.f, millimetre));
};

auto tDiagonal = test("FlyingCamera/diagonalsAreNoFasterAndHalfAxesAreSlower") = []
{
    using eacp::Maths::length;

    check(nearlyEqual(length(movedBy({1.f, 1.f, 1.f})), 10.f, millimetre));
    check(nearlyEqual(length(movedBy({0.5f, 0.f, 0.f})), 5.f, millimetre));
};

auto tSpeed = test("FlyingCamera/speedStepsAndFastChangeTheSpeed") = []
{
    auto camera = levelCameraAt({});
    camera.setSpeed(10.f);

    camera.update({.move = {1.f, 0.f, 0.f}, .fast = true, .seconds = 1.f});
    check(nearlyEqual(camera.getPosition().x, 50.f, millimetre));
    check(camera.getSpeed() == 10.f);

    camera.update({.speedSteps = 1.f});
    check(nearlyEqual(camera.getSpeed(), 12.f, millimetre));
    camera.update({.speedSteps = -1.f});
    check(nearlyEqual(camera.getSpeed(), 10.f, millimetre));

    camera.update({.speedSteps = 100.f});
    check(camera.getSpeed() == 2000.f);
    camera.update({.speedSteps = -100.f});
    check(camera.getSpeed() == 2.f);
};

auto tHalfSteps = test("FlyingCamera/twoHalfStepsEqualOneWholeStep") = []
{
    auto whole = FlyingCamera {};
    auto halves = whole;
    auto start = whole.getPosition();
    auto input = FlyingCameraInput {
        .move = {0.3f, -0.2f, 1.f}, .fast = true, .seconds = 0.1f};

    whole.update(input);

    input.seconds *= 0.5f;
    halves.update(input);
    halves.update(input);

    check(eacp::Maths::distance(whole.getPosition(), start) > 30.f);
    check(nearlyEqual(whole.getPosition(), halves.getPosition(), millimetre));
};
} // namespace FlyingCameraTests
