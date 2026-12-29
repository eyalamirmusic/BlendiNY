// Ported from Manhattan's city/crosswalks.js, Copyright (c) 2026 Blendi, under the MIT
// License. See THIRD_PARTY.md.

#include "Crossings.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Pedestrians
{
namespace
{
using Movement::PlanVector;

bool isReplacedBy(const CrosswalkSpan& span,
                  const eacp::Vector<CrosswalkSpan>& replacements)
{
    constexpr auto reach = 3.6;

    return std::ranges::any_of(
        replacements,
        [&](const CrosswalkSpan& other)
        {
            return std::abs(span.centre.x - other.centre.x) < reach
                   && std::abs(span.centre.z - other.centre.z) < reach;
        });
}

// Kerbs can curve, so a path can reach further than the crosswalk's record.
void includeKerbs(Crossing& crossing, const CrossingPath& path)
{
    for (auto& point: path.points)
    {
        if (point.distance != path.nearKerb && point.distance != path.farKerb)
            continue;

        auto metres = (point.position.x - crossing.centre.x) * crossing.along.x
                      + (point.position.z - crossing.centre.z) * crossing.along.z;
        crossing.roadStart = std::min(crossing.roadStart, metres);
        crossing.roadEnd = std::max(crossing.roadEnd, metres);
    }
}
} // namespace

Crossings::Crossings(const eacp::Vector<World::Tile>& tiles,
                     const Movement::CollisionWorld& world,
                     const SidewalkRoutes& routes)
{
    auto finder = CrossingPathFinder {tiles, world, routes};

    for (auto& span: crosswalkSpansOf(tiles, world.getGround()))
        addPathsAcross(span, finder);

    buildIndex();
}

Crossings::Crossings(const eacp::Vector<World::Tile>& tiles,
                     const Movement::CollisionWorld& world,
                     const SidewalkRoutes& routes,
                     const World::Soho& soho)
{
    auto finder = CrossingPathFinder {tiles, world, routes};
    auto sohoSpans = sohoCrosswalkSpans(soho);

    for (auto& span: sohoSpans)
        addPathsAcross(span, finder);

    for (auto& span: crosswalkSpansOf(tiles, world.getGround()))
    {
        if (!isReplacedBy(span, sohoSpans))
        {
            addPathsAcross(span, finder);
            continue;
        }

        ++counts.candidates;
        ++counts.replaced;
    }

    buildIndex();
}

void Crossings::addPathsAcross(const CrosswalkSpan& span, CrossingPathFinder& finder)
{
    ++counts.candidates;

    if (!span.isWhole)
    {
        ++counts.notWhole;
        return;
    }

    auto crossing = Crossing {.centre = span.centre,
                              .along = span.along,
                              .roadStart = -span.halfLength,
                              .roadEnd = span.halfLength,
                              .halfDepth = span.halfDepth,
                              .axis = span.axis,
                              .demand = span.demand};

    for (auto isForwards: {true, false})
    {
        auto result = finder.pathAcross(span, isForwards);

        if (auto* reason = std::get_if<NoPathReason>(&result))
            ++counts.withoutPath[(std::size_t) *reason];
        else
            crossing.paths.add(std::move(std::get<CrossingPath>(result)));
    }

    if (crossing.paths.empty())
        return;

    ++(crossing.paths.size() == 1 ? counts.withOnePath : counts.withTwoPaths);

    for (auto& path: crossing.paths)
    {
        includeKerbs(crossing, path);
        finder.reserveWaitingPlace(path);
    }

    crossings.add(std::move(crossing));
}

void Crossings::buildIndex()
{
    auto found = eacp::Vector<Place> {};

    for (auto index = 0; index < crossings.size(); ++index)
        found.add({crossings[index].centre, index});

    places = Movement::PlanGrid<Place> {found};
}

eacp::Vector<CrossingIndex> Crossings::crossingsNear(World::PointXZ point,
                                                     double radius) const
{
    auto centre = PlanVector {point.x, point.z};
    auto found = eacp::Vector<CrossingIndex> {};

    places.forEachWithin(
        centre, radius, [&](const Place& place) { found.add(place.crossing); });

    std::ranges::sort(found,
                      {},
                      [&](CrossingIndex index)
                      {
                          auto& place = crossings[index].centre;
                          return std::hypot(place.x - centre.x, place.z - centre.z);
                      });
    return found;
}
} // namespace blendiny::Pedestrians
