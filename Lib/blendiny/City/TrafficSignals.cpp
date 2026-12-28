#include "TrafficSignals.h"

#include "MastArms.h"

#include <blendiny/World/Angles.h>

#include <cmath>
#include <limits>

namespace blendiny::City
{
using Render::SignalHead;
using Render::SignalPost;
using Render::SignalSteel;
using Traffic::StreetAxis;
using World::Furniture;
using World::FurnitureKind;
using World::PointXZ;

namespace
{
// The point beside a pole where a head on a bracket hangs.
PointXZ headPlace(PointXZ pole, float yaw, float reach)
{
    constexpr auto forward = 0.16f;
    const auto sideways = World::localXAxis(yaw);
    const auto facing = World::localZAxis(yaw);

    return {pole.x + sideways.x * reach + facing.x * forward,
            pole.z + sideways.z * reach + facing.z * forward};
}

float distanceBetween(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

class SignalPlanner
{
public:
    SignalPlanner(const eacp::Vector<World::Tile>& tiles,
                  const Traffic::RoadGraph& graph,
                  const Movement::CollisionWorld& worldToUse)
        : world(worldToUse)
        , roads(graph)
        , arms(planMastArms(tiles, worldToUse))
    {
        for (const auto& tile: tiles)
            for (const auto& furniture: tile.furniture)
                if (furniture.kind == FurnitureKind::Lamp)
                    lamps.add(furniture.position, furniture.position);
    }

    SignalPost postAt(const Furniture& pole) const
    {
        const auto& [x, z] = pole.position;

        auto post = SignalPost {.foot = {x, world.floorHeight(pole.position), z},
                                .yaw = pole.yaw,
                                .heads = {},
                                .arm = {},
                                .steel = steelOf(pole.position)};

        const auto& yaws = std::get<World::SignalPole>(pole.detail).headYaws;
        const auto arm = arms.find(&pole);
        const auto hanging = arm == arms.end() ? -1 : arm->second.head;

        if (arm != arms.end())
        {
            post.arm = arm->second.arm;
            post.heads.add(headOf(pole, yaws[hanging], arm->second.reach));
        }

        auto lastPlace = std::optional<PointXZ> {};

        for (auto head = 0; head < yaws.size(); ++head)
        {
            if (head == hanging)
                continue;

            const auto reach = bracketReach(pole, yaws[head], lastPlace);
            lastPlace = headPlace(pole.position, yaws[head], reach);
            post.heads.add(headOf(pole, yaws[head], reach));
        }

        return post;
    }

private:
    SignalHead headOf(const Furniture& pole, float yaw, float reach) const
    {
        const auto road = roads.facedBy(pole.position, yaw);

        return {.yaw = yaw,
                .reach = reach,
                .axis = road ? roads[*road].axis : axisFacedBy(yaw)};
    }

    // On the road's side of the pole, but clear of its other head and of lamps.
    float bracketReach(const Furniture& pole,
                       float yaw,
                       std::optional<PointXZ> otherHead) const
    {
        constexpr auto usualReach = 0.632f;
        constexpr auto shortReach = 0.366f;
        constexpr auto closestHead = 0.63f;
        constexpr auto closestLamp = 0.56f;
        constexpr auto leastTurnToRoad = 0.41f;

        const auto [first, second] =
            std::get<World::SignalPole>(pole.detail).blades.yaws;
        const auto turnToRoad = std::sin(yaw - first) + std::sin(yaw - second);

        auto side = std::sin(yaw - pole.yaw) > 0.f ? -1.f : 1.f;

        if (std::abs(turnToRoad) > leastTurnToRoad)
            side = turnToRoad > 0.f ? 1.f : -1.f;

        auto place = headPlace(pole.position, yaw, side * usualReach);

        if (otherHead && distanceBetween(place, *otherHead) < closestHead)
        {
            side = -side;
            place = headPlace(pole.position, yaw, side * usualReach);
        }

        auto isBesideLamp = false;
        lamps.visitAround(
            place,
            [&](PointXZ lamp)
            { isBesideLamp |= distanceBetween(place, lamp) < closestLamp; });

        return side * (isBesideLamp ? shortReach : usualReach);
    }

    // The same in every run, and different between neighbours.
    static SignalSteel steelOf(PointXZ position)
    {
        const auto seed = std::llround(position.x * 100.f) * 31
                          + std::llround(position.z * 100.f) * 17;

        if (seed % 5 == 0)
            return SignalSteel::Dark;

        return seed % 3 == 0 ? SignalSteel::Middle : SignalSteel::Light;
    }

    const Movement::CollisionWorld& world;
    SignalledRoads roads;
    MastArms arms;
    NearbyItems<PointXZ> lamps;
};
} // namespace

StreetAxis axisFacedBy(float headYaw)
{
    const auto facing = World::localZAxis(headYaw);

    return std::abs(facing.x) > std::abs(facing.z) ? StreetAxis::Crosstown
                                                   : StreetAxis::Uptown;
}

SignalledRoads::SignalledRoads(const Traffic::RoadGraph& graphToUse)
    : graph(graphToUse)
{
    for (auto index = 0; index < graph.getRoads().size(); ++index)
        if (graph[index].hasSignal)
            roadsByEnd.add(graph[index].laneEnd, index);
}

std::optional<Traffic::RoadIndex> SignalledRoads::facedBy(PointXZ pole,
                                                          float headYaw) const
{
    constexpr auto farthestEnd = 35.f;
    constexpr auto leastFacing = 0.8f;

    // At this many metres further away, a road that runs straight at the head is as
    // good as one across it.
    constexpr auto metresPerTurn = 100.f;

    const auto facing = World::localZAxis(headYaw);
    auto leastCost = std::numeric_limits<float>::max();
    auto found = std::optional<Traffic::RoadIndex> {};

    roadsByEnd.visitAround(
        pole,
        [&](Traffic::RoadIndex index)
        {
            const auto& road = graph[index];
            const auto& direction = road.laneEndDirection;
            const auto distance = distanceBetween(road.laneEnd, pole);
            const auto towardsHead =
                -(direction.x * facing.x + direction.z * facing.z);

            const auto cost = distance + metresPerTurn * (1.f - towardsHead);

            if (towardsHead < leastFacing || distance > farthestEnd
                || cost >= leastCost)
                return;

            leastCost = cost;
            found = index;
        });

    return found;
}

TrafficSignals trafficSignalsOf(const eacp::Vector<World::Tile>& tiles,
                                const Traffic::RoadGraph& graph,
                                const Movement::CollisionWorld& world)
{
    const auto planner = SignalPlanner {tiles, graph, world};
    auto signals = TrafficSignals {};

    for (const auto& tile: tiles)
        for (const auto& furniture: tile.furniture)
            if (furniture.kind == FurnitureKind::Signal)
                signals[tile.key].add(planner.postAt(furniture));

    return signals;
}

eacp::Vector<eacp::Vector<Render::SignalInstance>>
    signalInstancesOf(const TrafficSignals& signals)
{
    auto tiles = eacp::Vector<eacp::Vector<Render::SignalInstance>> {};

    for (const auto& [key, posts]: signals)
    {
        auto& instances = tiles.create();

        for (const auto& post: posts)
            instances.add(Render::SignalInstance::from(post));
    }

    return tiles;
}
} // namespace blendiny::City
