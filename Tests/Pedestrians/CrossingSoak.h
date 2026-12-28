#pragma once

#include "../Traffic/TrafficSoak.h"
#include "CrossingWalkersCommon.h"

#include <map>
#include <set>

namespace PedestriansTests
{
enum class Yielding
{
    Off,
    On
};

inline bool touches(const blendiny::Traffic::VehicleAppearance& car,
                    const blendiny::Pedestrians::CrossingWalker& walker)
{
    constexpr auto bodyRadius = 0.25;

    auto size = sizeOf(car.kind.shell);
    auto x = walker.now.position.x - car.position.x;
    auto z = walker.now.position.z - car.position.z;
    auto along = std::abs(x * car.forward.x + z * car.forward.z);
    auto across = std::abs(x * car.forward.z - z * car.forward.x);

    return along < size.length * 0.5 + bodyRadius
           && across < size.width * 0.5 + bodyRadius;
}

// Plays the real city's traffic together with the people at its crosswalks, one step
// at a time, and looks for the mistakes of both.
struct CrossingSoak
{
    using PointXZ = blendiny::World::PointXZ;

    static constexpr auto stepSeconds = CrossingWatch::stepSeconds;

    explicit CrossingSoak(Yielding yieldingToUse)
        : yielding(yieldingToUse)
    {
    }

    void run(PointXZ viewer, double seconds)
    {
        auto steps = (int) std::lround(seconds / stepSeconds);

        for (auto count = 0; count < steps; ++count)
            step(viewer);
    }

    void step(PointXZ viewer)
    {
        auto doYield = yielding == Yielding::On;

        if (doYield)
            cars.traffic.setCrossingsInUse(people.people.getCrossingsInUse());

        cars.step(viewer);
        people.step(viewer, doYield ? &cars.traffic : nullptr);
        totalPeople += people.people.walkerCount();
        noteTouching();
        noteBlockedJunctions();
        noteYielding();
    }

    void noteTouching()
    {
        auto& all = cars.traffic.getAppearances();

        forEveryCrossingWalker(
            people.people,
            [&](const WalkerAtCrossing& each)
            {
                auto distance = each.walker.now.distance;

                if (distance < each.path.nearKerb || distance > each.path.farKerb)
                    return;

                for (auto index = 0; index < all.size(); ++index)
                    if (touches(all[index], each.walker))
                        touching.emplace(cars.traffic.getFleet()[index].number,
                                         each.walker.id);
            });
    }

    // By whoever stands in one that is kept clear for them.
    void noteBlockedJunctions()
    {
        auto kept = std::map<int, double> {};

        for (auto& vehicle: cars.traffic.getFleet())
        {
            if (vehicle.speed >= 0.1 || vehicle.holds.empty())
                continue;

            auto seconds = blocking[vehicle.number] + stepSeconds;
            kept[vehicle.number] = seconds;
            longestBlock = std::max(longestBlock, seconds);
        }

        blocking = std::move(kept);
    }

    // Cars that stand just before a crossing in use, on a bend or not.
    void noteYielding()
    {
        using namespace blendiny::Traffic;

        for (auto& crossing: people.people.getCrossingsInUse())
            for (auto& vehicle: cars.traffic.getFleet())
            {
                auto plan = MotionPlan {};
                limitForCrossing(
                    plan, vehicle, cars.traffic.getActiveRoads(), crossing);

                if (vehicle.speed < 0.1 && plan.room < 0.5)
                {
                    yielded.insert(vehicle.number);
                    lastYielding = {cars.time, cars.graph().poseAt(vehicle.place)};
                }
            }
    }

    int numTouched() const
    {
        auto ids = std::set<std::uint32_t> {};

        for (auto& [car, person]: touching)
            ids.insert(person);

        return (int) ids.size();
    }

    double meanPeople() const { return totalPeople / std::max(1, cars.numSteps); }

    struct Stop
    {
        double seconds = 0.0;
        blendiny::Traffic::RoadPose pose;
    };

    Yielding yielding;
    TrafficTests::TrafficSoak cars;
    CrossingWatch people;

    double totalPeople = 0.0;

    // The numbers of a car and a person on the road.
    std::set<std::pair<int, std::uint32_t>> touching;

    // By vehicle number.
    std::map<int, double> blocking;
    double longestBlock = 0.0;
    std::set<int> yielded;
    Stop lastYielding;
};
} // namespace PedestriansTests
