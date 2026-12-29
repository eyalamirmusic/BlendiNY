// The wheel arches are ported from Manhattan's parts/cars.js,
// Copyright (c) 2026 Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CarBodywork.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Render
{
namespace
{
struct WheelProfilePoint
{
    // A share of the wheel's width from its middle outwards, and of its radius.
    float out = 0.f;
    float radius = 0.f;
};
} // namespace

CarFlank::CarFlank(CarSurfaces& surfacesToUse,
                   HalfWidth halfWidthToUse,
                   float sideToUse)
    : surfaces(surfacesToUse)
    , halfWidth(std::move(halfWidthToUse))
    , side(sideToUse)
{
}

Vec3 CarFlank::at(float forward, float up, float proud) const
{
    return carPoint(forward, side * (halfWidth(forward, up) + proud), up);
}

void CarFlank::addGrid(const CarFinish& finish,
                       int along,
                       int across,
                       const CarSurfaces::Surface& surface) const
{
    const auto normalAt = [this](const Vec3& position)
    {
        constexpr auto reach = 0.01f;
        const auto forward = -position.z;
        const auto up = position.y;

        const auto widening = [&](float forwardReach, float upReach)
        {
            return (halfWidth(forward + forwardReach, up + upReach)
                    - halfWidth(forward - forwardReach, up - upReach))
                   / (2.f * reach);
        };

        return carPoint(-widening(reach, 0.f), side, -widening(0.f, reach));
    };

    surfaces.addGrid(finish, along, across, {side, 0.f, 0.f}, surface, normalAt);
}

void CarFlank::addLining(int along,
                         int across,
                         const CarSurfaces::Surface& surface) const
{
    surfaces.addGrid(CarFinishes::lining, along, across, {-side, 0.f, 0.f}, surface);
}

void addCabinWell(CarSurfaces& surfaces, const CabinWell& well)
{
    constexpr auto columns = 6;
    constexpr auto columnsAcross = 10;
    using CarFinishes::lining;

    const auto floorPoint = [&](float forward, float across)
    { return carPoint(forward, across * well.halfWidthAtFloor, well.floor); };

    const auto addWall =
        [&](float forward, float end, const std::function<Vec3(float)>& rim)
    {
        surfaces.addGrid(lining,
                         columnsAcross,
                         1,
                         carPoint(-end, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             const auto across = 2.f * u - 1.f;
                             const auto foot = floorPoint(forward, across);
                             return foot + (rim(across) - foot) * v;
                         });
    };

    for (auto side: {-1.f, 1.f})
        surfaces.addGrid(lining,
                         columns,
                         1,
                         {-side, 0.f, 0.f},
                         [&](float u, float v)
                         {
                             const auto forward =
                                 std::lerp(well.rear, well.front, u);
                             const auto foot = floorPoint(forward, side);
                             return foot + (well.sideRim(forward, side) - foot) * v;
                         });

    addWall(well.front, 1.f, well.frontRim);

    if (well.rearRim)
        addWall(well.rear, -1.f, well.rearRim);

    surfaces.addGrid(
        lining,
        1,
        1,
        {0.f, 1.f, 0.f},
        [&](float u, float v)
        { return floorPoint(std::lerp(well.rear, well.front, u), 2.f * v - 1.f); });
}

void CarFlank::addWheelArch(const WheelArch& arch,
                            const std::function<float(float)>& top) const
{
    constexpr auto pi = std::numbers::pi_v<float>;
    constexpr auto segments = 9;
    constexpr auto depth = 0.34f;
    const auto towardsAxle = Vec3 {0.f, -1.f, 0.f};

    const auto forwardAt = [&](float u, float radius)
    { return arch.axle - radius * std::cos(u * pi); };
    const auto upAt = [&](float u, float radius)
    { return arch.wheelRadius + radius * std::sin(u * pi); };

    addGrid(CarFinishes::paint,
            segments,
            4,
            [&](float u, float v)
            {
                const auto forward = forwardAt(u, arch.radius);
                return at(forward, std::lerp(upAt(u, arch.radius), top(forward), v));
            });

    addGrid(arch.flange,
            segments,
            1,
            [&](float u, float v)
            {
                const auto radius = arch.radius + arch.flangeWidth * v;
                return at(forwardAt(u, radius),
                          upAt(u, radius),
                          arch.flangeProud - 0.6f * arch.flangeProud * v);
            });

    surfaces.addGrid(CarFinishes::hollow,
                     segments,
                     1,
                     towardsAxle,
                     [&](float u, float v)
                     {
                         return at(forwardAt(u, arch.radius),
                                   upAt(u, arch.radius),
                                   arch.flangeProud - depth * v);
                     });

    surfaces.addGrid(CarFinishes::hollow,
                     segments,
                     1,
                     {side, 0.f, 0.f},
                     [&](float u, float v)
                     {
                         return at(forwardAt(u, arch.radius),
                                   std::lerp(arch.bottom, upAt(u, arch.radius), v),
                                   arch.flangeProud - depth);
                     });

    for (auto end: {-1.f, 1.f})
    {
        const auto forward = arch.axle + end * arch.radius;

        constexpr auto halfBacking = 0.028f;
        constexpr auto behindTheJoint = -0.011f;

        addGrid(CarFinishes::paint,
                1,
                4,
                [&](float u, float v)
                {
                    const auto here = forward + halfBacking * (2.f * u - 1.f);
                    return at(here,
                              std::lerp(arch.wheelRadius + 0.04f, top(here), v),
                              behindTheJoint);
                });

        surfaces.addGrid(CarFinishes::hollow,
                         1,
                         1,
                         carPoint(-end, 0.f, 0.f),
                         [&](float u, float v)
                         {
                             return at(forward,
                                       std::lerp(arch.bottom, arch.wheelRadius, v),
                                       arch.flangeProud - depth * u);
                         });

        addGrid(arch.flange,
                1,
                1,
                [&](float u, float v)
                {
                    return at(forward + end * arch.flangeWidth * u,
                              std::lerp(arch.bottom, arch.wheelRadius, v),
                              arch.flangeProud - 0.6f * arch.flangeProud * u);
                });
    }
}

void addCarWheel(CarSurfaces& surfaces, const CarWheelPlace& place)
{
    constexpr auto pi = std::numbers::pi_v<float>;
    constexpr auto segments = 16;
    constexpr auto coarseSegments = 8;
    constexpr auto hubSegments = 6;
    constexpr auto numSpokes = 5;
    constexpr auto tyreColour = 0x211f1du;
    constexpr auto rimColour = 0xb6b9b8u;
    constexpr auto discColour = 0x2c2d2eu;
    constexpr auto hubColour = 0x7d8182u;
    constexpr auto tyreProfile = std::array {WheelProfilePoint {-0.5f, 0.93f},
                                             WheelProfilePoint {-0.36f, 1.f},
                                             WheelProfilePoint {0.36f, 1.f},
                                             WheelProfilePoint {0.5f, 0.92f},
                                             WheelProfilePoint {0.47f, 0.7f}};

    const auto side = place.right < 0.f ? -1.f : 1.f;
    const auto outwards = Vec3 {side, 0.f, 0.f};
    const auto middle = carPoint(place.axle, place.right, place.radius);
    surfaces.setAxle(middle);

    // `out` is in shares of the width, and `radius` in shares of the wheel's.
    const auto around = [&](float angle, float out, float radius)
    {
        return middle
               + carPoint(place.radius * radius * std::sin(angle),
                          side * place.width * out,
                          place.radius * radius * std::cos(angle));
    };

    const auto addRing = [&](std::uint32_t colour,
                             int count,
                             const WheelProfilePoint& outer,
                             const WheelProfilePoint& inner,
                             const Vec3& facing)
    {
        surfaces.addGrid({place.part, colour},
                         count,
                         1,
                         facing,
                         [&](float u, float v)
                         {
                             return around(2.f * pi * u,
                                           std::lerp(outer.out, inner.out, v),
                                           std::lerp(outer.radius, inner.radius, v));
                         });
    };

    constexpr auto tyreRows = (int) tyreProfile.size() - 1;

    surfaces.addGrid({place.part, tyreColour},
                     segments,
                     tyreRows,
                     outwards,
                     [&](float u, float v)
                     {
                         const auto row =
                             std::min((int) (v * tyreRows), tyreRows - 1);
                         const auto& from = tyreProfile[(std::size_t) row];
                         const auto& to = tyreProfile[(std::size_t) row + 1];
                         const auto share = v * tyreRows - (float) row;

                         return around(2.f * pi * u,
                                       std::lerp(from.out, to.out, share),
                                       std::lerp(from.radius, to.radius, share));
                     });

    addRing(rimColour, segments, {0.48f, 0.7f}, {0.38f, 0.62f}, outwards);
    addRing(discColour, coarseSegments, {0.12f, 0.66f}, {0.12f, 0.02f}, outwards);
    addRing(hubColour, hubSegments, {0.4f, 0.17f}, {0.42f, 0.02f}, outwards);

    // The back, which shows below the vehicle.
    addRing(tyreColour, coarseSegments, {-0.48f, 0.98f}, {-0.48f, 0.02f}, -outwards);

    for (auto spoke = 0; spoke < numSpokes; ++spoke)
    {
        const auto middleAngle = 2.f * pi * (float) spoke / numSpokes;

        const auto edgeAt = [&](float edge, float along, float out)
        {
            const auto radius = std::lerp(0.12f, 0.64f, along);
            const auto halfAngle = std::lerp(0.75f, 0.19f, along);
            return around(middleAngle + edge * halfAngle, out, radius);
        };

        surfaces.addGrid({place.part, rimColour},
                         1,
                         1,
                         outwards,
                         [&](float u, float v)
                         { return edgeAt(2.f * u - 1.f, v, 0.39f); });

        for (auto edge: {-1.f, 1.f})
            surfaces.addGrid(
                {place.part, hubColour},
                1,
                1,
                around(middleAngle + 0.5f * pi * edge, 0.f, 1.f) - middle,
                [&](float u, float v)
                { return edgeAt(edge, v, std::lerp(0.12f, 0.39f, u)); });
    }

    surfaces.setAxle({});
}

void addCarWheels(CarSurfaces& surfaces, Traffic::VehicleShell shell, float inset)
{
    constexpr auto widthPerRadius = 0.62f;
    const auto size = Traffic::sizeOf(shell);
    const auto axles = axlesOf(shell);

    for (auto side: {-1.f, 1.f})
    {
        const auto place =
            CarWheelPlace {.axle = -axles.frontZ,
                           .right = side * (0.5f * size.width - inset),
                           .radius = size.wheelRadius,
                           .width = widthPerRadius * size.wheelRadius,
                           .part = CarPart::SteeredWheel};
        addCarWheel(surfaces, place);

        auto rear = place;
        rear.axle = -axles.rearZ;
        rear.part = CarPart::Wheel;
        addCarWheel(surfaces, rear);
    }
}
} // namespace blendiny::Render
