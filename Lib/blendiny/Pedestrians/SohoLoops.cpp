// Ported from Manhattan's parts/walkers.js and city/walkers.js, Copyright (c) 2026
// Blendi, under the MIT License. See THIRD_PARTY.md.

#include "SohoLoops.h"

#include <blendiny/Movement/PlanVector.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::Footprints;
using Movement::PlanVector;

// Metres out from the block's fronts, where nothing is in the way.
constexpr auto innerLoop = 1.21;
constexpr auto outerLoop = 2.145;
constexpr auto nearestToFronts = 0.73;

// To a walker's middle.
constexpr auto loopWallClearance = 0.3;
constexpr auto loopKerbClearance = 0.2;

// Between the two loops where buildings leave less room.
constexpr auto tightLoopDistance = 0.682;

constexpr auto quietSpacing = 29.0;

constexpr auto stationSpacing = 0.34;
constexpr auto stationsPerCorner = 8;

// Between a station and the next.
constexpr auto quickestSidestep = 0.111;
constexpr auto smoothingPasses = 9;

// A place on the block's edge, and the strip of free pavement straight out from it.
struct Station
{
    PlanVector at(double metresOut) const
    {
        return {front.x + outwards.x * metresOut, front.z + outwards.z * metresOut};
    }

    PlanVector front;

    // Of length 1.
    PlanVector outwards;

    // Metres out from the front, to a walker's middle.
    double nearest = 0.0;
    double furthest = 0.0;
};

using Stations = eacp::Vector<Station>;

// Between the building fronts.
struct Block
{
    // Clockwise as seen on a map, from the north-west.
    std::array<PlanVector, 4> corners() const
    {
        return {{{west, north}, {east, north}, {east, south}, {west, south}}};
    }

    double west = 0.0;
    double east = 0.0;
    double north = 0.0;
    double south = 0.0;
};

double endOf(const World::SohoStreet& street)
{
    return (double) street.centre + street.halfWidth;
}

double startOf(const World::SohoStreet& street)
{
    return (double) street.centre - street.halfWidth;
}

// The blocks beside Greene Street, the middle one of the streets, are the busiest.
double spacingOf(int column, int row)
{
    const auto isBesideGreene = column == 1 || column == 2;

    if (row == 1)
        return quietSpacing * (isBesideGreene ? 0.418 : 0.61);

    if (!isBesideGreene)
        return quietSpacing * 0.731;

    return quietSpacing * (row == 0 ? 0.536 : 0.639);
}

double kerbDistanceOf(const Station& station)
{
    constexpr auto pavement = (double) std::min(World::Soho::northSouthPavementWidth,
                                                World::Soho::eastWestPavementWidth);

    return pavement
           / std::max(std::abs(station.outwards.x), std::abs(station.outwards.z));
}

// How far the buildings stand out from the front, over the width of a walker.
double reachOfBuildings(const Station& station, const Footprints& footprints)
{
    constexpr auto coarseStep = 0.08;
    constexpr auto fineStep = 0.01;

    auto isBuilding = [&](double metresOut)
    {
        const auto middle = station.at(metresOut);
        const auto x = station.outwards.z * loopWallClearance;
        const auto z = -station.outwards.x * loopWallClearance;

        return footprints.contains(middle.rounded())
               || footprints.contains(
                   PlanVector {middle.x + x, middle.z + z}.rounded())
               || footprints.contains(
                   PlanVector {middle.x - x, middle.z - z}.rounded());
    };

    auto reach = kerbDistanceOf(station);

    while (reach > 0.0 && !isBuilding(reach))
        reach -= coarseStep;

    while (reach > 0.0 && isBuilding(reach))
        reach += fineStep;

    return std::max(reach, 0.0);
}

Station
    stationAt(PlanVector front, double quarterTurns, const Footprints& footprints)
{
    const auto angle = quarterTurns * std::numbers::pi * 0.5;
    auto station =
        Station {.front = front, .outwards = {std::sin(angle), -std::cos(angle)}};

    station.nearest = std::max(
        nearestToFronts, reachOfBuildings(station, footprints) + loopWallClearance);

    station.furthest = kerbDistanceOf(station) - loopKerbClearance;
    station.nearest = std::min(station.nearest, station.furthest);
    return station;
}

void addSide(Stations& stations,
             PlanVector start,
             PlanVector end,
             int quarterTurns,
             const Footprints& footprints)
{
    const auto length = std::hypot(end.x - start.x, end.z - start.z);
    const auto count = (int) std::ceil(length / stationSpacing);

    for (auto index = 0; index < count; ++index)
    {
        const auto part = (double) index / count;
        const auto front = PlanVector {std::lerp(start.x, end.x, part),
                                       std::lerp(start.z, end.z, part)};
        stations.add(stationAt(front, quarterTurns, footprints));
    }
}

void addCorner(Stations& stations,
               PlanVector corner,
               int quarterTurns,
               const Footprints& footprints)
{
    for (auto index = 0; index < stationsPerCorner; ++index)
        stations.add(stationAt(
            corner, quarterTurns + (double) index / stationsPerCorner, footprints));
}

// So that walkers step aside before they reach an obstacle.
void narrowGradually(Station& station, const Station& neighbour)
{
    const auto wanted =
        std::max(station.nearest, neighbour.nearest - quickestSidestep);
    station.nearest = std::min(station.furthest, wanted);
}

Stations stationsRound(const Block& block, const Footprints& footprints)
{
    const auto corners = block.corners();
    auto stations = Stations {};

    for (auto side = 0; side < 4; ++side)
    {
        const auto end = corners[(side + 1) % 4];
        addSide(stations, corners[side], end, side, footprints);
        addCorner(stations, end, side, footprints);
    }

    const auto count = stations.size();

    // Twice round, so that what narrows the first stations also reaches the last.
    for (auto step = 1; step < 2 * count; ++step)
        narrowGradually(stations[step % count], stations[(step - 1) % count]);

    for (auto step = 2 * count - 1; step > 0; --step)
        narrowGradually(stations[(step - 1) % count], stations[step % count]);

    return stations;
}

double metresOutAt(const Station& station, bool isInner)
{
    const auto loopDistance =
        std::min(tightLoopDistance, station.furthest - station.nearest);

    return isInner ? std::max(station.nearest, innerLoop)
                   : std::max(station.nearest + loopDistance, outerLoop);
}

eacp::Vector<PlanVector> loopAlong(const Stations& stations, bool isInner)
{
    const auto count = stations.size();
    auto metresOut = eacp::Vector<double> {};

    for (const auto& station: stations)
        metresOut.add(metresOutAt(station, isInner));

    for (auto pass = 0; pass < smoothingPasses; ++pass)
    {
        for (auto index = 0; index < count; ++index)
        {
            const auto before = metresOut[(index + count - 1) % count];
            const auto after = metresOut[(index + 1) % count];
            const auto smoothed = (before + after + 2.0 * metresOut[index]) * 0.25;

            metresOut[index] = std::clamp(
                smoothed, stations[index].nearest, stations[index].furthest);
        }
    }

    auto points = eacp::Vector<PlanVector> {};

    for (auto index = 0; index < count; ++index)
        points.add(stations[index].at(metresOut[index]));

    return points;
}

SidewalkRoute
    routeAlong(const eacp::Vector<PlanVector>& points, int id, double spacing)
{
    auto route = SidewalkRoute {};
    route.id = id;
    route.isLoop = true;
    route.isOneWay = true;
    route.lowest = points[0].rounded();
    route.highest = route.lowest;

    for (auto index = 0; index < points.size(); ++index)
    {
        const auto start = points[index];
        const auto end = points[(index + 1) % points.size()];
        const auto dx = end.x - start.x;
        const auto dz = end.z - start.z;
        const auto length = std::hypot(dx, dz);

        route.legs.add(
            {.startDistance = route.length,
             .endDistance = route.length + length,
             .start = start.rounded(),
             .direction = {(float) (dx / length), (float) (dz / length)}});
        route.length += length;
        route.include(end.rounded());
    }

    route.populate(spacing);
    return route;
}
} // namespace

eacp::Vector<SidewalkRoute> sohoLoops(const World::Soho& soho,
                                      const Movement::Footprints& footprints)
{
    const auto& columns = soho.northSouthStreets;
    const auto& rows = soho.eastWestStreets;
    auto loops = eacp::Vector<SidewalkRoute> {};

    for (auto row = 0; row + 1 < rows.size(); ++row)
    {
        for (auto column = 0; column + 1 < columns.size(); ++column)
        {
            const auto block = Block {.west = endOf(columns[column]),
                                      .east = startOf(columns[column + 1]),
                                      .north = endOf(rows[row]),
                                      .south = startOf(rows[row + 1])};
            const auto stations = stationsRound(block, footprints);
            const auto spacing = spacingOf(column, row);

            const auto inner = loopAlong(stations, true);
            auto outer = loopAlong(stations, false);
            std::ranges::reverse(outer);

            loops.add(routeAlong(inner, firstSohoLoopId + loops.size(), spacing));
            loops.add(routeAlong(outer, firstSohoLoopId + loops.size(), spacing));
        }
    }

    return loops;
}
} // namespace blendiny::Pedestrians
