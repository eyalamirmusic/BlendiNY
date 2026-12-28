#include <blendiny/Sound/Listener.h>

#include <eacp/Core/Maths/Constants.h>

#include <NanoTest/NanoTest.h>

#include <cmath>

using namespace nano;
using namespace blendiny::Sound;

namespace ListenerTests
{
using eacp::Maths::halfPi;
using eacp::Maths::nearlyEqual;
using eacp::Maths::Vec3;

constexpr auto body = Vec3 {120.f, 1.6f, -340.f};
constexpr auto updateSeconds = 0.044f;

constexpr auto uptown = Vec3 {0.f, 0.f, -1.f};
constexpr auto toTheRight = Vec3 {1.f, 0.f, 0.f};

bool near(float a, float b)
{
    return nearlyEqual(a, b, 1.e-4f);
}

bool near(const Vec3& a, const Vec3& b)
{
    return length(a - b) < 1.e-3f;
}

Listener facing(float yaw)
{
    auto listener = Listener {};
    listener.update({.body = body, .camera = body, .yaw = yaw});
    return listener;
}

Listener movingAt(const Vec3& velocity)
{
    auto listener = Listener {};
    listener.update({.body = body, .camera = body, .velocity = velocity});
    return listener;
}

Listener withCamera(const Vec3& cameraOffset, EarPlacement placement)
{
    auto listener = Listener {};
    listener.update(
        {.body = body, .camera = body + cameraOffset, .placement = placement});
    return listener;
}

float dopplerOf(const Listener& listener, const Vec3& from, const Vec3& velocity)
{
    auto source = Source {.position = body + from, .velocity = velocity};
    return *listener.targetsFor(source).speed;
}

auto tPanFollowsYaw = test("Listener/sourceOnTheRightPansRightAtEveryYaw") = []
{
    for (auto degrees = -360; degrees <= 360; degrees += 15)
    {
        auto yaw = eacp::Maths::radians((float) degrees);
        auto forward = Vec3 {std::sin(yaw), 0.f, -std::cos(yaw)};
        auto right = cross(forward, Vec3 {0.f, 1.f, 0.f});
        auto listener = facing(yaw);

        check(listener.panTo(body + right * 30.f) > 0.8f);
        check(listener.panTo(body - right * 30.f) < -0.8f);
        check(near(listener.panTo(body + forward * 30.f), 0.f));
        check(near(listener.panTo(body - forward * 30.f), 0.f));
    }
};

auto tYawConvention = test("Listener/yawGrowsClockwiseFromUptown") = []
{
    auto east = body + toTheRight * 30.f;

    check(facing(0.f).panTo(east) > 0.8f);
    check(near(facing(halfPi).panTo(east), 0.f));
    check(facing(halfPi).panTo(body + uptown * 30.f) < -0.8f);
};

auto tPanSoftening = test("Listener/closeSourcesPanNearTheCentre") = []
{
    auto listener = facing(0.f);
    auto rule = PanRule {.width = 0.8f, .softening = 3.f};

    check(near(listener.panTo(body + toTheRight * 4.f, rule), 0.64f));
    check(listener.panTo(body + toTheRight * 0.1f, rule) < 0.03f);
    check(listener.panTo(body, {.softening = 0.f}) == 0.f);
};

auto tClosingSource = test("Listener/closingSourceRisesInPitch") = []
{
    auto still = facing(0.f);
    auto ahead = uptown * 50.f;

    check(dopplerOf(still, ahead, uptown * -20.f) > 1.05f);
    check(dopplerOf(still, ahead, uptown * 20.f) < 0.95f);
    check(near(dopplerOf(still, ahead, toTheRight * 20.f), 1.f));
};

auto tMovingListener = test("Listener/movingTowardsASourceRaisesItsPitch") = []
{
    auto moving = movingAt(uptown * 20.f);

    check(dopplerOf(moving, uptown * 50.f, {}) > 1.05f);
    check(dopplerOf(moving, uptown * -50.f, {}) < 0.95f);
    check(near(dopplerOf(moving, uptown * 50.f, uptown * 20.f), 1.f));
};

auto tNoDoppler = test("Listener/sourceWithoutVelocityKeepsItsSpeed") = []
{
    auto source = Source {.position = body + uptown * 50.f, .speed = 0.67f};
    check(movingAt(uptown * 20.f).targetsFor(source).speed == 0.67f);
};

auto tDopplerScalesSpeed = test("Listener/dopplerMultipliesTheSourcesSpeed") = []
{
    auto source = Source {.position = body + uptown * 100.f,
                          .velocity = uptown * -34.3f,
                          .pan = {.softening = 0.f},
                          .speed = 0.9f};

    check(near(*facing(0.f).targetsFor(source).speed, 1.f));
};

auto tDistanceRule = test("Listener/distanceRuleFallsToZeroAtItsReach") = []
{
    auto rule = DistanceRule {
        .power = 2.f, .reach = 40.f, .exponent = 2.f, .rolloff = 0.05f};

    check(near(rule.gainAt(0.f), 2.f));
    check(near(rule.gainAt(20.f), 0.25f));
    check(rule.gainAt(40.f) == 0.f);
    check(rule.gainAt(60.f) == 0.f);
    check(DistanceRule {}.gainAt(5000.f) == 1.f);
};

auto tGainUsesDistance = test("Listener/gainFollowsTheSoftenedDistance") = []
{
    auto source = Source {.position = body + uptown * 4.f,
                          .distance = {.reach = 10.f, .softening = 3.f}};

    check(near(facing(0.f).targetsFor(source).gain, 0.5f));
};

auto tEarPlacement = test("Listener/earsMovePartOfTheWayToTheCamera") = []
{
    auto camera = Vec3 {0.f, 1.f, 4.f};

    auto earsOf = [&](EarPlacement placement)
    { return withCamera(camera, placement).getPosition(); };

    check(near(earsOf(EarPlacement::AtBody), body));
    check(near(earsOf(EarPlacement::BehindWalker), body + camera * 0.64f));
    check(near(earsOf(EarPlacement::BehindBicycle), body + camera * 0.73f));
    check(near(earsOf(EarPlacement::BehindCar), body + camera));
};

auto tFarCamera = test("Listener/aCameraTooFarAwayLeavesTheEarsOnTheBody") = []
{
    auto earsAt = [](const Vec3& camera, EarPlacement placement)
    { return withCamera(camera, placement).getPosition(); };

    check(near(earsAt({0.f, 0.f, 5.f}, EarPlacement::BehindWalker), body));
    check(near(earsAt({0.f, 0.f, 12.f}, EarPlacement::BehindCar), body));
    check(near(earsAt({0.f, 7.5f, 4.f}, EarPlacement::BehindCar), body));
};

auto tEarEasing = test("Listener/earsEaseTowardsAMovedCamera") = []
{
    auto listener = facing(0.f);
    auto camera = Vec3 {0.f, 0.f, 6.f};
    auto input = ListenerInput {.body = body,
                                .camera = body + camera,
                                .placement = EarPlacement::BehindCar,
                                .seconds = 1.f / 16.f};

    listener.update(input);
    check(near(listener.getPosition(), body + camera * 0.632121f));
    check(near(listener.getVelocity(), {}));

    input.seconds = 0.4f;
    listener.update(input);
    check(near(listener.getPosition(), body + camera));
};

auto tDerivedVelocity = test("Listener/velocityComesFromTheBodysMovement") = []
{
    auto listener = facing(0.f);
    auto moveBy = [&, position = body](const Vec3& step) mutable
    {
        position = position + step;
        listener.update(
            {.body = position, .camera = position, .seconds = updateSeconds});
        return listener.getVelocity();
    };

    auto walk = moveBy({0.f, 0.5f, -0.066f});
    check(nearlyEqual(walk.z, -1.5f, 0.01f));
    check(walk.y == 0.f);

    check(nearlyEqual(length(moveBy({8.f, 0.f, 0.f})), 42.f, 0.01f));
    check(near(moveBy({20.f, 0.f, 0.f}), {}));
};

auto tCarPanWidth = test("Listener/carPanNarrowsAsTheCameraMovesAway") = []
{
    auto panFrom = [](float metresBehind)
    {
        return withCamera({0.f, 0.f, metresBehind}, EarPlacement::BehindCar)
            .carPan(0.8f);
    };

    check(near(panFrom(0.f), 0.8f));
    check(near(panFrom(1.18f), 0.8f));
    check(near(panFrom(6.56f), 0.8f * 0.255f));
    check(near(panFrom(9.f), 0.8f * 0.255f));
};

auto tCarPanSide = test("Listener/carPanFollowsTheCarAcrossTheScreen") = []
{
    auto cameraRight = withCamera({4.f, 0.f, 4.f}, EarPlacement::BehindCar);
    auto cameraLeft = withCamera({-4.f, 0.f, 4.f}, EarPlacement::BehindCar);

    check(cameraRight.carPan(0.f) < -0.3f);
    check(near(cameraLeft.carPan(0.f), -cameraRight.carPan(0.f)));
    check(cameraLeft.carPan(10.f) == 1.f);
    check(cameraRight.carPan(-10.f) == -1.f);
};
} // namespace ListenerTests
