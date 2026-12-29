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
    camera.look({100.f, 0.f});
    check(camera.getForward().x > 0.f);
    check(nearlyEqual(camera.getForward().y, 0.f));

    camera = levelCameraAt({});
    camera.look({0.f, 100.f});
    check(camera.getForward().y < 0.f);
    check(nearlyEqual(camera.getForward().x, 0.f));
};

auto tLookByFov = test("FlyingCamera/looksFinerWhenZoomedIn") = []
{
    auto turnedBy100Counts = [](float fovDegrees)
    {
        auto camera = levelCameraAt({});
        camera.setVerticalFov(radians(fovDegrees));
        camera.look({100.f, 100.f});
        check(nearlyEqual(camera.getPitch(), -camera.getYaw()));
        return camera.getYaw();
    };

    check(nearlyEqual(turnedBy100Counts(68.f), 0.2652f, 0.00001f));
    check(nearlyEqual(turnedBy100Counts(22.f), 0.0858f, 0.00001f));
};

auto tZoom = test("FlyingCamera/theWheelZoomsInEvenStepsWithinLimits") = []
{
    constexpr auto tolerance = 0.00001f;
    auto camera = levelCameraAt({});
    camera.setVerticalFov(radians(68.f));

    camera.zoomByWheel(100.f);
    check(nearlyEqual(camera.getVerticalFov(), radians(71.2f), tolerance));
    camera.zoomByWheel(-200.f);
    check(nearlyEqual(camera.getVerticalFov(), radians(64.8f), tolerance));

    camera.zoomByWheel(-100000.f);
    check(nearlyEqual(camera.getVerticalFov(), radians(22.f), tolerance));
    camera.zoomByWheel(100000.f);
    check(nearlyEqual(camera.getVerticalFov(), radians(85.f), tolerance));
};

auto tPitch = test("FlyingCamera/pitchStopsShortOfVertical") = []
{
    auto camera = levelCameraAt({});

    camera.look({0.f, -100000.f});
    check(nearlyEqual(camera.getPitch(), radians(89.1f)));
    check(nearlyEqual(camera.getView().linearDeterminant(), 1.f, 0.0001f));

    camera.look({0.f, 200000.f});
    check(nearlyEqual(camera.getPitch(), radians(-89.1f)));
    check(nearlyEqual(camera.getView().linearDeterminant(), 1.f, 0.0001f));
};
} // namespace FlyingCameraTests
