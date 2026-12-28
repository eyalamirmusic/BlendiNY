#pragma once

#include "CrosswalkSpans.h"
#include "SidewalkRoutes.h"

#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Movement/PlanGrid.h>

#include <array>
#include <cstddef>
#include <map>
#include <variant>

namespace blendiny::Pedestrians
{
struct CrossingPathPoint
{
    Movement::PlanVector position;

    // From the path's start.
    double distance = 0.0;
};

// Out of a sidewalk's stream of walkers, over the road, and into the stream on the
// other side. Every distance is in metres from the path's start.
struct CrossingPath
{
    double length() const { return points.back().distance; }

    // Of length 1, in which the road is crossed.
    Movement::PlanVector direction;

    // At least two.
    eacp::Vector<CrossingPathPoint> points {};

    // Where people wait for the signal.
    double waitingPoint = 0.0;

    double nearKerb = 0.0;
    double farKerb = 0.0;

    // As far behind the far kerb as the waiting point is behind the near one.
    double farWaitingPoint = 0.0;
};

// Why nobody can cross in one direction.
enum class NoPathReason
{
    NoKerb,
    PostAtKerb,
    WaitingPlaceTaken,
    NoSidewalkRoute,
    SidewalkRouteEnds,
    OffSidewalk,
    InsideBuilding,
    PostInTheWay,
    RoadTooWide,
    RoadInterrupted
};

constexpr auto numNoPathReasons = (std::size_t) NoPathReason::RoadInterrupted + 1;

using CrossingPathResult = std::variant<CrossingPath, NoPathReason>;

// Keeps references to everything it is given. One thread at a time.
class CrossingPathFinder
{
public:
    CrossingPathFinder(const eacp::Vector<World::Tile>& tiles,
                       const Movement::CollisionWorld& worldToUse,
                       const SidewalkRoutes& routesToUse);

    // The other way when `isForwards` is false, against CrosswalkSpan::along. People
    // keep to the left. The reason is that of the lane nearest to the middle.
    CrossingPathResult pathAcross(const CrosswalkSpan& span, bool isForwards) const;

    // No path of another crosswalk will wait at the place where this one does.
    void reserveWaitingPlace(const CrossingPath& path);

private:
    // Part of a leg, short enough to be found quickly.
    struct LegPiece
    {
        Movement::PlanVector centre() const { return middle; }
        double reach() const { return halfLength; }

        Movement::PlanVector middle;
        double halfLength = 0.0;
        RouteIndex route = 0;
        int leg = 0;
    };

    // From the kerb to the end of one side's path.
    struct Approach
    {
        Movement::PlanVector kerb;

        // The first is the waiting point.
        eacp::Vector<Movement::PlanVector> points {};
    };

    struct Joint
    {
        RouteIndex route = 0;
        double distance = 0.0;

        // 1 towards the route's end, -1 towards its start.
        double travel = 1.0;

        // Less is better.
        double score = 0.0;
    };

    using ApproachResult = std::variant<Approach, NoPathReason>;
    using PointsResult =
        std::variant<eacp::Vector<Movement::PlanVector>, NoPathReason>;

    CrossingPathResult pathBeside(const CrosswalkSpan& span,
                                  Movement::PlanVector direction,
                                  double metresLeft) const;

    // `outwards` points away from the road. `flow` is 1 for people who leave the road
    // and -1 for those who come to it.
    ApproachResult approachFrom(Movement::PlanVector start,
                                Movement::PlanVector outwards,
                                double flow,
                                bool mayLeaveRoutes) const;

    // Straight on or round a corner, whichever goes furthest over the pavement. Empty
    // where there is too little of it.
    eacp::Vector<Movement::PlanVector>
        pointsOverPavement(Movement::PlanVector waitingPoint,
                           Movement::PlanVector outwards,
                           double flow) const;

    std::optional<double> metresToKerb(Movement::PlanVector start,
                                       Movement::PlanVector outwards) const;

    eacp::Vector<Joint> jointsNear(Movement::PlanVector kerb,
                                   Movement::PlanVector outwards) const;

    PointsResult pointsAlong(const Joint& joint,
                             Movement::PlanVector waitingPoint,
                             Movement::PlanVector outwards,
                             double flow) const;

    std::optional<NoPathReason> obstacleAt(Movement::PlanVector point,
                                           double postClearance) const;

    std::optional<NoPathReason> obstacleBetween(Movement::PlanVector from,
                                                Movement::PlanVector to,
                                                double postClearance) const;

    std::optional<NoPathReason> obstacleOnRoad(Movement::PlanVector nearKerb,
                                               Movement::PlanVector direction,
                                               double metres) const;

    bool isBlockedByPost(Movement::PlanVector point, double clearance) const;
    bool isSidewalk(Movement::PlanVector point) const;
    bool isWaitingPlaceTaken(Movement::PlanVector point) const;

    const Movement::CollisionWorld& world;
    const SidewalkRoutes& routes;
    Movement::Posts trunks;
    Movement::PlanGrid<LegPiece> pieces;

    // By the square of 1 m that they are in.
    std::map<std::pair<int, int>, eacp::Vector<Movement::PlanVector>> waitingPlaces;
};
} // namespace blendiny::Pedestrians
