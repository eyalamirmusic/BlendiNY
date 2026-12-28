#include "Listener.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Sound
{
using eacp::Maths::Vec3;

namespace
{
constexpr auto metresOfTeleport = 9.f;
constexpr auto speedOfSound = 343.f;

struct EarReach
{
    float shareOfCameraOffset = 0.f;
    float maxSquaredCameraDistance = 0.f;
};

EarReach earReachOf(EarPlacement placement)
{
    switch (placement)
    {
        case EarPlacement::AtBody:
            return {};
        case EarPlacement::BehindWalker:
            return {0.64f, 22.f};
        case EarPlacement::BehindBicycle:
            return {0.73f, 22.f};
        case EarPlacement::BehindCar:
            return {1.f, 132.f};
    }

    return {};
}

float levelLength(const Vec3& value)
{
    return std::hypot(value.x, value.z);
}

Vec3 wantedEarOffset(const ListenerInput& input)
{
    constexpr auto maxCameraHeight = 7.f;

    auto reach = earReachOf(input.placement);
    auto toCamera = input.camera - input.body;
    auto metres = levelLength(toCamera);

    if (metres * metres >= reach.maxSquaredCameraDistance
        || std::abs(toCamera.y) >= maxCameraHeight)
        return {};

    return toCamera * reach.shareOfCameraOffset;
}

// Zero for a source exactly at the ears, softened or not.
float shareOfDistance(float metres, float distance)
{
    return distance > 0.f ? metres / distance : 0.f;
}
} // namespace

float DistanceRule::gainAt(float metres) const
{
    auto nearness = std::clamp(1.f - metres / reach, 0.f, 1.f);
    return power * std::pow(nearness, exponent) / (1.f + rolloff * metres);
}

void Listener::update(const ListenerInput& input)
{
    auto metresMoved = body ? levelLength(input.body - *body)
                            : std::numeric_limits<float>::infinity();

    updateVelocity(input, metresMoved);
    updateOffset(input, metresMoved);

    body = input.body;
    position = input.body + offset;
    right = {std::cos(input.yaw), 0.f, std::sin(input.yaw)};

    updateCarPan();
}

void Listener::updateVelocity(const ListenerInput& input, float metresMoved)
{
    constexpr auto minSeconds = 0.004f;
    constexpr auto maxSpeed = 42.f;

    velocity = input.velocity.value_or(Vec3 {});

    if (input.velocity || input.seconds <= minSeconds
        || metresMoved >= metresOfTeleport)
        return;

    auto perSecond =
        std::min(1.f / input.seconds, maxSpeed / std::max(0.001f, metresMoved));

    auto moved = input.body - *body;
    velocity = Vec3 {moved.x, 0.f, moved.z} * perSecond;
}

void Listener::updateOffset(const ListenerInput& input, float metresMoved)
{
    constexpr auto easingPerSecond = 16.f;
    constexpr auto maxEasedSeconds = 0.35f;

    auto jumps = metresMoved > metresOfTeleport || input.seconds > maxEasedSeconds;
    auto eased = 1.f - std::exp(-std::max(0.f, input.seconds) * easingPerSecond);

    offset = offset + (wantedEarOffset(input) - offset) * (jumps ? 1.f : eased);
}

void Listener::updateCarPan()
{
    constexpr auto sideSoftening = 1.48f;
    constexpr auto metresAtFullWidth = 1.18f;
    constexpr auto metresToNarrowest = 5.38f;
    constexpr auto widthLost = 0.745f;

    auto metres = levelLength(offset);
    auto narrowing =
        std::clamp((metres - metresAtFullWidth) / metresToNarrowest, 0.f, 1.f);

    carSide = -dot(offset, right) / std::hypot(metres, sideSoftening);
    carWidth = 1.f - widthLost * narrowing;
}

float Listener::distanceTo(const Vec3& point, float softening) const
{
    return std::hypot(length(point - position), softening);
}

float Listener::panTo(const Vec3& point, const PanRule& rule) const
{
    auto metresRight = dot(point - position, right);
    return rule.width
           * shareOfDistance(metresRight, distanceTo(point, rule.softening));
}

float Listener::dopplerFor(const Source& source) const
{
    if (!source.velocity)
        return 1.f;

    auto toSource = source.position - position;
    auto distance = distanceTo(source.position, source.pan.softening);
    auto approach = shareOfDistance(dot(velocity, toSource), distance);
    auto retreat = shareOfDistance(dot(*source.velocity, toSource), distance);

    return (speedOfSound + approach) / (speedOfSound + retreat);
}

VoiceTargets Listener::targetsFor(const Source& source) const
{
    auto metres = distanceTo(source.position, source.distance.softening);

    return {.gain = source.distance.gainAt(metres),
            .pan = panTo(source.position, source.pan),
            .speed = source.speed * dopplerFor(source)};
}

float Listener::carPan(float acrossCar) const
{
    constexpr auto sideWeight = 0.57f;
    return std::clamp(sideWeight * carSide + acrossCar * carWidth, -1.f, 1.f);
}
} // namespace blendiny::Sound
