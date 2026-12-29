#pragma once

#include "CrossingDemand.h"
#include "CrossingPath.h"

namespace blendiny::Pedestrians
{
// Into Crossings::getCrossings().
using CrossingIndex = int;

// A crosswalk that people walk over. Metres.
struct Crossing
{
    Movement::PlanVector centre;

    // Of length 1, in the direction in which people walk.
    Movement::PlanVector along;

    // From the centre along `along` to the ends of the road that people cross.
    double roadStart = 0.0;
    double roadEnd = 0.0;

    // Half of the crosswalk's extent across `along`.
    double halfDepth = 0.0;

    // The street whose green its walkers follow: see secondsLeftToCross(). Cars of the
    // other street drive over the crosswalk, and so do cars that turn.
    Traffic::StreetAxis axis = Traffic::StreetAxis::Uptown;

    CrossingDemand demand {};

    // One or two, in opposite directions.
    eacp::Vector<CrossingPath> paths {};
};

struct CrossingCounts
{
    int of(NoPathReason reason) const { return withoutPath[(std::size_t) reason]; }

    // Signalled crosswalks, those of SoHo included.
    int candidates = 0;

    // Of those, the ones that make way for SoHo's, and the ones without room for all
    // their stripes. Nobody looks for paths there.
    int replaced = 0;
    int notWhole = 0;

    int withOnePath = 0;
    int withTwoPaths = 0;

    // Directions of the others in which nobody can cross, by NoPathReason.
    std::array<int, numNoPathReasons> withoutPath {};
};

// Every crosswalk of the city that people walk over. Never changes, and keeps nothing
// that it is built from, so it is safe to use from several threads at once.
class Crossings
{
public:
    // The paths keep clear of the world's posts and buildings.
    Crossings(const eacp::Vector<World::Tile>& tiles,
              const Movement::CollisionWorld& world,
              const SidewalkRoutes& routes);

    // With SoHo's, which the tiles leave out. The world and the routes must include
    // SoHo.
    Crossings(const eacp::Vector<World::Tile>& tiles,
              const Movement::CollisionWorld& world,
              const SidewalkRoutes& routes,
              const World::Soho& soho);

    const eacp::Vector<Crossing>& getCrossings() const { return crossings; }

    const Crossing& operator[](CrossingIndex crossing) const
    {
        return crossings[crossing];
    }

    const CrossingCounts& getCounts() const { return counts; }

    // Those with their centre within `radius` metres, the nearest first.
    eacp::Vector<CrossingIndex> crossingsNear(World::PointXZ point,
                                              double radius) const;

private:
    struct Place
    {
        Movement::PlanVector centre() const { return position; }
        double reach() const { return 0.0; }

        Movement::PlanVector position;
        CrossingIndex crossing = 0;
    };

    void addPathsAcross(const CrosswalkSpan& span, CrossingPathFinder& finder);
    void buildIndex();

    eacp::Vector<Crossing> crossings;
    CrossingCounts counts;
    Movement::PlanGrid<Place> places;
};
} // namespace blendiny::Pedestrians
