#pragma once

#include "CarInTheWay.h"
#include "Crossings.h"
#include "PedestrianAppearance.h"
#include "PersonShape.h"

#include <blendiny/Traffic/Traffic.h>
#include <blendiny/World/Terrain.h>

#include <cstdint>
#include <optional>

namespace blendiny::Pedestrians
{
// Somebody on a CrossingPath. Metres, seconds and radians.
struct CrossingWalker
{
    struct State
    {
        // Along the path.
        double distance = 0.0;

        Movement::PlanVector position;

        // As in PedestrianAppearance.
        double heading = 0.0;
        double strideWeight = 1.0;

        double speed = 0.0;
    };

    std::uint32_t id = 0;
    PersonShape shape;

    // When nothing is in the way.
    double fullSpeed = 0.0;

    double age = 0.0;

    // May not go beyond the waiting point yet.
    bool isHeldAtKerb = false;

    // After the last step, and after the one before it.
    State now;
    State before;
};

// `seconds` after the last step, or before it when negative, at the same speed and
// signal. Those who wait stay behind the kerb.
WalkerPose poseOnPath(const CrossingWalker& walker,
                      const CrossingPath& path,
                      double seconds);

// The people on one CrossingPath.
struct CrossingLane
{
    // Whoever goes first is first.
    eacp::Vector<CrossingWalker> walkers;

    // Everyone who ever came, the walkers included.
    int numArrived = 0;

    // By the city's clock.
    double nextArrival = 0.0;
};

struct ActiveCrossing
{
    CrossingIndex crossing = 0;

    // In the order of Crossing::paths.
    eacp::Vector<CrossingLane> lanes;

    // Out of reach: nobody comes any more, and it is gone once nobody sees its people.
    bool isClosing = false;
};

// The people at the crosswalks around the viewer. They come up to the kerb, wait for
// their signal, cross, walk on and fade out. The same calls always give the same
// people. Nobody sets off in front of a car that cannot stop, and whoever has set off
// goes on. Use it from one thread.
class CrossingWalkers
{
public:
    static constexpr auto stepSeconds = 1.0 / 30.0;

    // At all crossings together, when somebody comes to a quiet or a busy one.
    static constexpr auto mostWalkers = 22;
    static constexpr auto mostWalkersWhenBusy = 31;

    // Views both, which must outlive it. Has no people until the first update.
    CrossingWalkers(const Crossings& crossingsToUse,
                    const World::Terrain& terrainToUse);

    // Call once per frame, with the time that the city's signals show. The viewer may
    // jump. When the clock jumps, or at first, people have been coming for up to one
    // cycle of the signals already. Without traffic every crossing is clear of cars.
    // Update the traffic first, and give it the crossings in use before its next one.
    // People wait before the player's car, on the road too. Null when there is none.
    void update(World::PointXZ viewer,
                double citySeconds,
                const Traffic::Traffic* traffic = nullptr,
                const CarInTheWay* car = nullptr);

    // Where somebody walks over the road or is about to. Valid until the next update.
    const eacp::Vector<Traffic::CrossingInUse>& getCrossingsInUse() const
    {
        return crossingsInUse;
    }

    // Where cars make way for the walker with this id. Nothing for those who have not
    // set off yet or are across.
    std::optional<Traffic::CrossingInUse> stripKeptClearFor(std::uint32_t id) const;

    // Up to one step ahead of the appearances.
    const eacp::Vector<ActiveCrossing>& getActiveCrossings() const { return active; }

    // Calls visit(const CrossingWalker&, const CrossingPath&) as of getActiveCrossings().
    template <typename Visitor>
    void forEachWalker(Visitor&& visit) const
    {
        for (auto& crossing: active)
            for (auto index = 0; index < crossing.lanes.size(); ++index)
                for (auto& walker: crossing.lanes[index].walkers)
                    visit(walker, (*crossings)[crossing.crossing].paths[index]);
    }

    int walkerCount() const;

    // Of everyone who is not invisible. Valid until the next update.
    const eacp::Vector<PedestrianAppearance>& getAppearances() const
    {
        return appearances;
    }

private:
    void step(World::PointXZ viewer,
              double citySeconds,
              const Traffic::Traffic* traffic,
              const CarInTheWay* car);

    // Takes everyone off the crossings that are not clear.
    void makeWayFor(const Traffic::Traffic& traffic);
    void collectCrossingsInUse();

    void refresh(World::PointXZ viewer, double citySeconds);
    void open(CrossingIndex index, double citySeconds);
    void populateQuietLane(const Crossing& crossing,
                           int pathIndex,
                           CrossingLane& lane,
                           bool isGreen);
    void populateBusyLane(const Crossing& crossing,
                          int pathIndex,
                          CrossingLane& lane,
                          bool isGreen);

    void
        welcome(ActiveCrossing& crossing, World::PointXZ viewer, double citySeconds);

    // Null, and nobody comes, where somebody is in the way or `mostInTotal` people are
    // at the crossings already. Valid until the next one comes.
    CrossingWalker* add(const Crossing& crossing,
                        int pathIndex,
                        CrossingLane& lane,
                        double distance,
                        int mostInTotal);

    // Calls isClear() when somebody is about to set off.
    template <typename IsClear>
    void walk(const CrossingPath& path,
              CrossingLane& lane,
              double secondsLeft,
              const CarInTheWay* car,
              IsClear&& isClear);
    double speedBehindOthers(const CrossingWalker& walker) const;
    bool isAnyoneNear(Movement::PlanVector point) const;

    void updateAppearances(World::PointXZ viewer, double partOfStep);
    PedestrianAppearance appearanceOf(const CrossingWalker& walker,
                                      const CrossingPath& path,
                                      double partOfStep) const;

    const Crossings* crossings = nullptr;
    const World::Terrain* terrain = nullptr;
    eacp::Vector<ActiveCrossing> active;
    eacp::Vector<PedestrianAppearance> appearances;
    eacp::Vector<Traffic::CrossingInUse> crossingsInUse;

    // Since the clock was 0.
    std::optional<std::int64_t> stepsDone;

    double nextRefresh = 0.0;
    World::PointXZ refreshedAt;
};
} // namespace blendiny::Pedestrians
