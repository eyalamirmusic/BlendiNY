#pragma once

#include "SidewalkRoom.h"

#include <cstdint>
#include <limits>
#include <map>
#include <optional>

namespace blendiny::Pedestrians
{
class CrossingWalkers;

// Moves the walkers near the viewer sideways off their routes' lines, so that they
// pass each other, people at crossings and a player on foot without touching, and then
// back. They also walk round the player's car on the sidewalk, or wait where there is
// no way round and catch up afterwards. Works in steps of its own that depend on the
// city's clock alone, whatever the frame rate.
class StepsAside
{
public:
    // Both must outlive this.
    StepsAside(const SidewalkRoutes& routesToUse,
               const Movement::CollisionWorld& world);

    struct Viewer
    {
        World::PointXZ position;

        // People do not step round anyone who flies or drives.
        bool isOnFoot = false;
    };

    // Call once per frame, before apply(). Where the clock or the viewer jumps, it
    // plays the last few seconds around the viewer first. The people at crossings, if
    // there are any, must be up to date for the same clock. They keep to their paths,
    // so only the walkers on routes make way. The car changes nothing for anyone while
    // it is on the road.
    void update(const Viewer& viewer,
                double citySeconds,
                const CrossingWalkers* crossingWalkers = nullptr,
                const CarInTheWay* car = nullptr);

    // `walker` is as SidewalkRoutes gives it for the clock of the last update().
    PosedWalker apply(PosedWalker walker) const;

    // Everyone where they are at the last update(), in the order of SidewalkRoutes,
    // and then those who are late.
    eacp::Vector<PosedWalker> walkersNear(World::PointXZ centre,
                                          double radius) const;

private:
    struct Offset
    {
        bool isZero() const;
        void ease(double target);

        // Metres to the walker's left, and per second.
        double side = 0.0;
        double speed = 0.0;

        // Walked beyond what the route's own pace gives, or less than that.
        double extraMetres = 0.0;
    };

    // Of someone who may have had to wait.
    struct Clock
    {
        bool isOnTime() const;

        // Behind the city's clock.
        double secondsLate = 0.0;

        // Of the walker's own pace.
        double rate = 1.0;

        // As in PedestrianAppearance.
        double strideWeight = 1.0;
    };

    struct Pass
    {
        bool isOver() const;
        void advanceClock();

        Offset before;
        Offset now;

        Clock clockBefore;
        Clock clock;

        // The side of the player on which the walker goes by, or 0.
        double sideOfPlayer = 0.0;

        // The same for the car. Further off the line than anyone else goes, until
        // the walker is back on it.
        double sideOfCar = 0.0;
        bool isRoundCar = false;

        // By the city's clock, when to look for a way round the car again.
        double nextLook = 0.0;

        // Before the walker must wait, and the pace at which they walk them.
        double metresLeft = std::numeric_limits<double>::infinity();
        double pace = 1.0;

        double secondsStuck = 0.0;
    };

    struct Neighbour;
    struct Encounter;

    void startAgain(std::int64_t lastStep);
    void takeStep(const CrossingWalkers* crossingWalkers, std::int64_t lastStep);

    // Leaves only those in `passes` whom nobody sees at the moment.
    eacp::Vector<Neighbour> findNeighbours(double seconds);

    bool isOutOfSight(RouteWalker walker, double seconds) const;
    std::optional<WalkerPose> poseAfter(const Neighbour& neighbour,
                                        double seconds) const;
    void aimRoundCar(Neighbour& neighbour, double citySeconds) const;
    bool isWayRoundCar(const Neighbour& neighbour,
                       const CarInTheWay::Outline& outline,
                       double offset) const;
    void stepSideways(Neighbour& neighbour, double citySeconds) const;
    void waitOffLine(Neighbour& neighbour, double citySeconds) const;
    void slowDownInBends(Neighbour& neighbour, double citySeconds) const;
    void lookAhead(eacp::Vector<Neighbour>& neighbours) const;
    double roomOutwards(const Neighbour& neighbour, double direction) const;
    PosedWalker offLine(PosedWalker walker, const Pass& pass) const;
    std::optional<PosedWalker> shown(const PosedWalker& onTime) const;
    void aimRoundPlayer(Neighbour& neighbour) const;
    void aimRoundEachOther(eacp::Vector<Neighbour>& neighbours) const;
    std::optional<Encounter> encounterOf(Neighbour& a, Neighbour& b) const;
    double extraMetresOfStep(const Neighbour& neighbour,
                             double side,
                             double speed) const;
    double roomAhead(Neighbour& neighbour, double direction) const;

    const SidewalkRoutes* routes = nullptr;
    SidewalkRoom room;

    std::optional<Viewer> lastViewer;

    // Only during update(), and only while it stands on a sidewalk.
    const CarInTheWay* car = nullptr;

    // Of the last update().
    double lastSeconds = 0.0;

    // Counted since the clock was 0.
    std::int64_t step = 0;

    // How much of the last step is done, from 0 to 1.
    double stepShare = 1.0;

    // Of those who are off their line or late, or go round somebody or the car.
    std::map<RouteWalker, Pass> passes;
};
} // namespace blendiny::Pedestrians
