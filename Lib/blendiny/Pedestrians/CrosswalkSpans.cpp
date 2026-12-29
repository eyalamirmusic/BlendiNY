// Ported from Manhattan's city/crosswalks.js and city/sohoWalk.js, Copyright (c) 2026
// Blendi, under the MIT License. See THIRD_PARTY.md.

#include "CrosswalkSpans.h"

#include <blendiny/Movement/PlanGrid.h>
#include <blendiny/Shapes/RoadMarkingMesh.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/Surface.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;
using Traffic::StreetAxis;

struct SignalPlace
{
    PlanVector centre() const { return position; }
    double reach() const { return 0.0; }

    PlanVector position;
};

using SignalPlaces = Movement::PlanGrid<SignalPlace>;
using TilesByKey = std::map<World::TileKey, const World::Tile*>;

SignalPlaces signalPlacesOf(const eacp::Vector<World::Tile>& tiles)
{
    auto places = eacp::Vector<SignalPlace> {};

    for (auto& tile: tiles)
        for (auto& furniture: tile.furniture)
            if (furniture.kind == World::FurnitureKind::Signal)
                places.add({{furniture.position.x, furniture.position.z}});

    return SignalPlaces {places};
}

bool hasSignalWithin(const SignalPlaces& signals, PlanVector centre, double radius)
{
    auto isFound = false;
    signals.forEachWithin(
        centre, radius, [&](const SignalPlace&) { isFound = true; });
    return isFound;
}

double stretchOf(const World::RoadMarking& marking)
{
    return std::hypot(1.0, (double) marking.skew);
}

// Nothing when it is too short, too long, or at an angle to both of the city's axes.
std::optional<CrosswalkSpan> spanOf(const World::RoadMarking& marking)
{
    constexpr auto shortest = 2.43;
    constexpr auto longest = 13.4;
    constexpr auto largestSkew = 0.48;
    constexpr auto smallestAxisShare = 0.71;

    auto across = World::localXAxis(marking.yaw);
    auto deep = World::localZAxis(marking.yaw);
    auto skew = (double) marking.skew;
    auto stretch = stretchOf(marking);

    auto span = CrosswalkSpan {};
    span.centre = {marking.centre.x, marking.centre.z};
    span.along = {(across.x + skew * deep.x) / stretch,
                  (across.z + skew * deep.z) / stretch};
    span.halfLength = marking.width * 0.5 * stretch;
    span.start = -span.halfLength;
    span.end = span.halfLength;
    span.halfDepth = marking.length * 0.5;
    span.demand = crossingDemandAt(span.centre, span.halfDepth);

    auto isCrosstown = std::abs(across.x) > std::abs(across.z);
    span.axis = isCrosstown ? StreetAxis::Crosstown : StreetAxis::Uptown;

    auto axisShare = std::abs(isCrosstown ? span.along.x : span.along.z);

    if (span.halfLength < shortest || span.halfLength > longest
        || std::abs(skew) > largestSkew || axisShare < smallestAxisShare)
        return {};

    return span;
}

eacp::Vector<const World::Tile*> tilesRound(World::TileKey key,
                                            const TilesByKey& tilesByKey)
{
    auto found = eacp::Vector<const World::Tile*> {};

    for (auto i: {-1, 0, 1})
        for (auto j: {-1, 0, 1})
        {
            auto tile = tilesByKey.find({key.i + i, key.j + j});

            if ((i != 0 || j != 0) && tile != tilesByKey.end())
                found.add(tile->second);
        }

    return found;
}

// The kerbs can be metres outside the record's width, so the search starts just inside
// the last stripes.
void startFromPaint(CrosswalkSpan& span,
                    const Shapes::WholeCrosswalk& crosswalk,
                    double stretch)
{
    constexpr auto pastLastBar = 0.25;
    constexpr auto insidePaint = 0.16;

    auto reachOf = [&](double bar)
    { return std::max(0.0, (bar + pastLastBar) * stretch - insidePaint); };

    span.start = -reachOf(-crosswalk.lowestBar);
    span.end = reachOf(crosswalk.highestBar);
}

void addSpansOf(const World::Tile& tile,
                const TilesByKey& tilesByKey,
                const SignalPlaces& signals,
                const Movement::GroundLevels& ground,
                eacp::Vector<CrosswalkSpan>& spans)
{
    constexpr auto signalReach = 11.0;

    auto spansByMarking = std::map<int, CrosswalkSpan> {};

    for (auto index = 0; index < tile.roadMarkings.size(); ++index)
    {
        auto& marking = tile.roadMarkings[index];

        if (marking.type != World::MarkingType::Crosswalk)
            continue;

        auto span = spanOf(marking);

        if (!span
            || !hasSignalWithin(
                signals, span->centre, span->halfLength + signalReach))
            continue;

        auto under = ground.levelAt(marking.centre);

        if (!under || under->surface != (int) World::Surface::Asphalt)
            continue;

        span->isWhole = false;
        spansByMarking.emplace(index, *span);
    }

    if (spansByMarking.empty())
        return;

    for (auto& crosswalk:
         Shapes::wholeCrosswalksOf(tile, tilesRound(tile.key, tilesByKey)))
    {
        auto found = spansByMarking.find(crosswalk.marking);

        if (found == spansByMarking.end())
            continue;

        found->second.isWhole = true;
        startFromPaint(found->second,
                       crosswalk,
                       stretchOf(tile.roadMarkings[crosswalk.marking]));
    }

    for (auto& [index, span]: spansByMarking)
        spans.add(span);
}
} // namespace

eacp::Vector<CrosswalkSpan> crosswalkSpansOf(const eacp::Vector<World::Tile>& tiles,
                                             const Movement::GroundLevels& ground)
{
    auto signals = signalPlacesOf(tiles);
    auto tilesByKey = TilesByKey {};

    for (auto& tile: tiles)
        tilesByKey.emplace(tile.key, &tile);

    auto spans = eacp::Vector<CrosswalkSpan> {};

    for (auto& tile: tiles)
        addSpansOf(tile, tilesByKey, signals, ground, spans);

    return spans;
}

eacp::Vector<CrosswalkSpan> sohoCrosswalkSpans(const World::Soho& soho)
{
    constexpr auto metresFromRoad = 1.926;
    constexpr auto halfDepth = 1.499;

    // Wooster Street south of Prince Street, which is bare stone.
    constexpr auto unpaintedAvenue = -75.f;
    constexpr auto unpaintedStreet = -315.f;

    auto spans = eacp::Vector<CrosswalkSpan> {};

    auto add = [&](PlanVector centre,
                   StreetAxis axis,
                   double halfRoad,
                   const CrossingDemand& demand)
    {
        auto isCrosstown = axis == StreetAxis::Crosstown;
        spans.add({.centre = centre,
                   .along = {isCrosstown ? 1.0 : 0.0, isCrosstown ? 0.0 : 1.0},
                   .halfLength = halfRoad,
                   .start = -halfRoad,
                   .end = halfRoad,
                   .halfDepth = halfDepth,
                   .axis = axis,
                   .demand = demand,
                   .mayLeaveRoutes = true});
    };

    for (auto& avenue: soho.northSouthStreets)
        for (auto& street: soho.eastWestStreets)
        {
            auto halfAvenue =
                (double) avenue.halfWidth - World::Soho::northSouthPavementWidth;
            auto halfStreet =
                (double) street.halfWidth - World::Soho::eastWestPavementWidth;
            auto demand = sohoCrossingDemandAt({avenue.centre, street.centre});

            for (auto side: {-1.0, 1.0})
            {
                auto isUnpainted = avenue.centre == unpaintedAvenue
                                   && street.centre == unpaintedStreet && side > 0.0;

                if (!isUnpainted)
                    add({avenue.centre,
                         street.centre + side * (halfStreet + metresFromRoad)},
                        StreetAxis::Crosstown,
                        halfAvenue,
                        demand);

                add({avenue.centre + side * (halfAvenue + metresFromRoad),
                     street.centre},
                    StreetAxis::Uptown,
                    halfStreet,
                    demand);
            }
        }

    return spans;
}
} // namespace blendiny::Pedestrians
