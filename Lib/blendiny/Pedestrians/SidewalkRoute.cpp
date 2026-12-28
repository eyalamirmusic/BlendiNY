// Ported from Manhattan's city/walkers.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "SidewalkRoute.h"

#include "Decimetres.h"
#include "PersonHash.h"

#include <blendiny/Traffic/LaneRandom.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Pedestrians
{
namespace
{
constexpr auto routeSeedOffset = 3924577u;
constexpr auto ticketSeedOffset = 57289u;

// Metres between walkers, by how busy the route is.
constexpr auto spacings = std::array {63.0, 31.0, 23.8, 18.82, 15.0};

constexpr auto slowestSpeed = 1.225;
constexpr auto speedRange = 0.332;

double spacingOf(int route)
{
    return spacings[(std::uint32_t) route % spacings.size()];
}

void addLegs(SidewalkRoute& route, const World::SidewalkSection& section)
{
    auto distance = toDecimetres(section.start);
    auto start = section.path.front();

    for (auto end: section.path)
    {
        auto dx = (double) (toDecimetres(end.x) - toDecimetres(start.x));
        auto dz = (double) (toDecimetres(end.z) - toDecimetres(start.z));
        auto length = std::hypot(dx, dz);
        auto roundedLength = (int) std::lround(length);

        if (roundedLength > 0)
        {
            route.legs.add(
                {.startDistance = toMetres(distance),
                 .endDistance = toMetres(distance + roundedLength),
                 .start = start,
                 .direction = {(float) (dx / length), (float) (dz / length)},
                 .stretch = length / roundedLength});
            distance += roundedLength;
        }

        start = end;
    }
}
} // namespace

void SidewalkRoute::include(World::PointXZ point)
{
    lowest = {std::min(lowest.x, point.x), std::min(lowest.z, point.z)};
    highest = {std::max(highest.x, point.x), std::max(highest.z, point.z)};
}

void SidewalkRoute::populate(double spacing)
{
    seed = personHash((std::uint32_t) id + routeSeedOffset);

    auto wanted = std::floor(streamLength() / spacing + 0.5);
    walkersPerStream = std::max(1, (int) wanted);
    gap = streamLength() / walkersPerStream;

    auto random = Traffic::LaneRandom::withSeed(seed);

    for (auto& speed: speeds)
        speed = slowestSpeed + speedRange * random.next();
}

WalkerIdentity SidewalkRoute::identityOf(int walker) const
{
    auto walkerSeed = seed + (std::uint32_t) walker;
    auto place = walker % walkersPerStream;

    auto identity = WalkerIdentity {};
    identity.id = personHash(walkerSeed);
    identity.stream = walker / walkersPerStream;
    identity.phase = (place + 0.16 + 0.68 * unitPersonHash(walkerSeed)) * gap;
    identity.ticket = unitPersonHash(walkerSeed + ticketSeedOffset);

    auto random = Traffic::LaneRandom::withSeed(identity.id);
    [[maybe_unused]] auto outfit = random.next();
    identity.delay = 2.0 * std::numbers::pi * random.next();
    return identity;
}

SidewalkRoute joinSections(const RouteSections& sections)
{
    auto& first = *sections.begin()->second;

    auto route = SidewalkRoute {};
    route.id = first.route;
    route.length = toMetres(toDecimetres(first.routeLength));
    route.isLoop = first.isLoop;
    route.lowest = first.path.front();
    route.highest = first.path.front();

    for (auto& [start, section]: sections)
    {
        addLegs(route, *section);

        for (auto point: section->path)
            route.include(point);
    }

    route.populate(spacingOf(route.id));
    return route;
}
} // namespace blendiny::Pedestrians
