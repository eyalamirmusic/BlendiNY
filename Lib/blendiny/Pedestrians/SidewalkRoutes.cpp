#include "SidewalkRoutes.h"

#include "Decimetres.h"
#include "PersonShape.h"
#include "RoutesRoundObstacles.h"
#include "SohoLoops.h"
#include "WalkerMotion.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Pedestrians
{
namespace
{
double distanceOutside(double value, double lowest, double highest)
{
    return std::max({lowest - value, value - highest, 0.0});
}

bool mayHaveWalkersNear(const SidewalkRoute& route,
                        World::PointXZ centre,
                        double radius)
{
    auto x = distanceOutside(centre.x, route.lowest.x, route.highest.x);
    auto z = distanceOutside(centre.z, route.lowest.z, route.highest.z);
    return std::hypot(x, z) <= radius + widestLane;
}

bool isWithin(World::PointXZ point, World::PointXZ centre, double radius)
{
    return std::hypot((double) point.x - centre.x, (double) point.z - centre.z)
           <= radius;
}
} // namespace

SidewalkRoutes::SidewalkRoutes(const eacp::Vector<World::Tile>& tiles)
{
    auto sectionsById = std::map<int, RouteSections> {};

    for (auto& tile: tiles)
        for (auto& section: tile.sidewalks)
            sectionsById[section.route].emplace(toDecimetres(section.start),
                                                &section);

    routes.reserve((int) sectionsById.size());

    for (auto& [id, sections]: sectionsById)
        routes.add(joinSections(sections));
}

SidewalkRoutes::SidewalkRoutes(const eacp::Vector<World::Tile>& tiles,
                               const World::Soho& soho,
                               const Movement::Footprints& footprints)
    : SidewalkRoutes(tiles)
{
    for (auto& loop: sohoLoops(soho, footprints))
        routes.add(loop);
}

void SidewalkRoutes::keepOff(const eacp::Vector<Bridges::Bridge>& bridges,
                             const eacp::Vector<World::Ring>& walls,
                             const Movement::CollisionWorld& world)
{
    keepOffObstacles(routes, bridges, walls, world);
}

std::optional<RouteIndex> SidewalkRoutes::find(int id) const
{
    auto found =
        std::ranges::lower_bound(routes, id, std::less {}, &SidewalkRoute::id);

    if (found == routes.end() || found->id != id)
        return {};

    return (RouteIndex) (found - routes.begin());
}

WalkerIdentity SidewalkRoutes::identityOf(RouteWalker walker) const
{
    return routes[walker.route].identityOf(walker.walker);
}

std::optional<WalkerPose> SidewalkRoutes::poseAt(RouteWalker walker,
                                                 double citySeconds) const
{
    return poseOnRoute(routes[walker.route], identityOf(walker), citySeconds);
}

eacp::Vector<PosedWalker> SidewalkRoutes::walkersNear(World::PointXZ centre,
                                                      double radius,
                                                      double citySeconds) const
{
    auto found = eacp::Vector<PosedWalker> {};

    for (auto index = 0; index < routes.size(); ++index)
    {
        if (!mayHaveWalkersNear(routes[index], centre, radius))
            continue;

        for (auto number = 0; number < routes[index].numWalkers(); ++number)
        {
            auto walker = RouteWalker {index, number};
            auto pose = poseAt(walker, citySeconds);

            if (pose && isWithin(pose->position, centre, radius))
                found.add({walker, *pose});
        }
    }

    return found;
}

PedestrianAppearance SidewalkRoutes::appearanceOf(const PosedWalker& walker,
                                                  float height) const
{
    const auto id = identityOf(walker.walker).id;
    const auto& pose = walker.pose;

    return {.id = id,
            .position = pose.position,
            .height = height,
            .heading = (float) pose.heading,
            .gait = PersonShape::from(id).gaitAfter(pose.metresWalked),
            .pace = (float) pose.pace,
            .strideWeight = (float) pose.strideWeight,
            .isWaiting = pose.strideWeight == 0.0};
}
} // namespace blendiny::Pedestrians
