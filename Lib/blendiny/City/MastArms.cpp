#include "MastArms.h"

#include "NearbyItems.h"

#include <blendiny/World/Angles.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::City
{
using World::Furniture;
using World::FurnitureKind;
using World::PointXZ;

namespace
{
constexpr auto armLength = Render::MastArm::length;

float planDistance(PointXZ a, PointXZ b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

struct ArmCandidate
{
    PointXZ tip() const { return {foot.x + along.x, foot.z + along.z}; }

    float distanceTo(PointXZ point) const
    {
        const auto x = point.x - foot.x;
        const auto z = point.z - foot.z;
        const auto share = std::clamp(
            (x * along.x + z * along.z) / (armLength * armLength), 0.f, 1.f);

        return std::hypot(x - share * along.x, z - share * along.z);
    }

    bool crosses(const ArmCandidate& other) const
    {
        const auto determinant = along.x * other.along.z - along.z * other.along.x;

        if (std::abs(determinant) < 0.001f)
            return false;

        const auto x = other.foot.x - foot.x;
        const auto z = other.foot.z - foot.z;
        const auto here = (x * other.along.z - z * other.along.x) / determinant;
        const auto there = (x * along.z - z * along.x) / determinant;

        return here > 0.f && here < 1.f && there > 0.f && there < 1.f;
    }

    bool clashesWith(const ArmCandidate& other) const
    {
        constexpr auto clearance = 1.43f;

        return crosses(other)
               || std::min(distanceTo(other.tip()), other.distanceTo(tip()))
                      < clearance;
    }

    const Furniture* pole = nullptr;
    PointXZ foot;

    // From the foot to below the arm's end.
    PointXZ along;

    float headYaw = 0.f;
    PlannedMastArm plan;
    float score = 0.f;
};

class ArmPlanner
{
public:
    ArmPlanner(const eacp::Vector<World::Tile>& tiles,
               const Movement::CollisionWorld& worldToUse)
        : world(worldToUse)
    {
        for (const auto& tile: tiles)
        {
            for (const auto& tree: tile.trees)
                trees.add(tree.position, tree.position);

            for (const auto& furniture: tile.furniture)
                if (furniture.kind == FurnitureKind::Signal
                    || furniture.kind == FurnitureKind::Lamp)
                    poles.add(furniture.position, &furniture);
        }

        for (const auto& tile: tiles)
            for (const auto& furniture: tile.furniture)
                if (furniture.kind == FurnitureKind::Signal)
                    addCandidatesOf(furniture);
    }

    MastArms choose()
    {
        std::ranges::stable_sort(candidates,
                                 [](const ArmCandidate& a, const ArmCandidate& b)
                                 { return a.score > b.score; });

        for (auto isFirstOfApproach: {true, false})
            for (const auto& candidate: candidates)
                if (!arms.contains(candidate.pole)
                    && !(isFirstOfApproach && isApproachServed(candidate))
                    && isClear(candidate))
                {
                    arms[candidate.pole] = candidate.plan;
                    chosen.add(candidate.foot, candidate);
                }

        return std::move(arms);
    }

private:
    void addCandidatesOf(const Furniture& pole)
    {
        const auto& signal = std::get<World::SignalPole>(pole.detail);

        for (auto head = 0; head < signal.headYaws.size(); ++head)
            addCandidatesOf(pole, signal, head);
    }

    void addCandidatesOf(const Furniture& pole,
                         const World::SignalPole& signal,
                         int head)
    {
        constexpr auto closestHeads = 0.56f;
        constexpr auto closestBlade = 0.77f;
        constexpr auto leastTurnToRoad = 0.41f;

        const auto yaw = signal.headYaws[head];
        const auto [first, second] = signal.blades.yaws;
        const auto turnToRoad = std::sin(yaw - first) + std::sin(yaw - second);

        for (auto other = 0; other < signal.headYaws.size(); ++other)
            if (other != head
                && std::cos(yaw - signal.headYaws[other]) > closestHeads)
                return;

        if (std::abs(turnToRoad) < leastTurnToRoad
            || std::max(std::cos(yaw - first), std::cos(yaw - second))
                   > closestBlade)
            return;

        const auto side = turnToRoad < 0.f ? -1.f : 1.f;
        const auto facing = World::localZAxis(yaw);
        const auto sideways = World::localXAxis(yaw);
        const auto towardsRoad = PointXZ {side * sideways.x, side * sideways.z};
        const auto width = roadWidthBeside(pole.position, towardsRoad, facing);

        if (width == 0.f)
            return;

        for (auto forward: {0.f, 0.92f, -0.92f})
        {
            const auto span = std::sqrt(armLength * armLength - forward * forward);
            auto candidate = ArmCandidate {
                .pole = &pole,
                .foot = pole.position,
                .along = {span * towardsRoad.x + forward * facing.x,
                          span * towardsRoad.z + forward * facing.z},
                .headYaw = yaw,
                .plan = {.head = head,
                         .reach = side * span,
                         .arm = {.forward = forward, .lift = 0.f}},
                .score = width + (signal.headYaws.size() == 1 ? 24.f : 0.f)
                         - std::abs(forward) * 2.f};

            if (!isOverRoad(candidate, facing) || !liftOverRoad(candidate))
                continue;

            candidates.add(candidate);
        }
    }

    // 0 where it is too narrow for an arm.
    float roadWidthBeside(PointXZ foot, PointXZ towardsRoad, PointXZ facing) const
    {
        constexpr auto metresBehindHead = 2.55f;
        auto width = 0.f;

        for (auto reached: {7.7f, 10.7f, 13.5f, 16.5f, 20.f})
        {
            if (!world.isRoad(
                    {foot.x + reached * towardsRoad.x - metresBehindHead * facing.x,
                     foot.z + reached * towardsRoad.z
                         - metresBehindHead * facing.z}))
                break;

            width = reached;
        }

        return width;
    }

    bool isOverRoad(const ArmCandidate& candidate, PointXZ facing) const
    {
        struct Probe
        {
            float share;
            float forward;
        };

        constexpr auto probes = std::array {Probe {1.f, 0.f},
                                            Probe {0.89f, 0.28f},
                                            Probe {1.1f, 0.35f},
                                            Probe {0.62f, 0.97f}};
        const auto& [x, z] = candidate.foot;

        return std::ranges::all_of(
            probes,
            [&](const Probe& probe)
            {
                return world.isRoad(
                    {x + probe.share * candidate.along.x + probe.forward * facing.x,
                     z + probe.share * candidate.along.z
                         + probe.forward * facing.z});
            });
    }

    // Keeps the head clear of lorries where the road rises. False where it cannot.
    bool liftOverRoad(ArmCandidate& candidate) const
    {
        constexpr auto highestLift = 0.34f;
        const auto& terrain = world.getTerrain();

        candidate.plan.arm.lift = std::max(0.f,
                                           terrain.heightAt(candidate.tip())
                                               - terrain.heightAt(candidate.foot));

        return candidate.plan.arm.lift <= highestLift;
    }

    bool isApproachServed(const ArmCandidate& candidate) const
    {
        constexpr auto junctionSize = 35.f;
        constexpr auto sameDirection = 0.08f;
        auto isServed = false;

        chosen.visitAround(
            candidate.foot,
            [&](const ArmCandidate& other)
            {
                isServed |=
                    std::abs(other.headYaw - candidate.headYaw) < sameDirection
                    && planDistance(other.foot, candidate.foot) < junctionSize;
            });

        return isServed;
    }

    bool isClear(const ArmCandidate& candidate) const
    {
        constexpr auto fromSignal = 1.65f;
        constexpr auto fromLamp = 0.79f;
        constexpr auto fromTree = 2.22f;
        auto clear = true;

        poles.visitAround(
            candidate.foot,
            [&](const Furniture* pole)
            {
                const auto distance =
                    pole->kind == FurnitureKind::Signal ? fromSignal : fromLamp;
                clear &= pole == candidate.pole
                         || candidate.distanceTo(pole->position) >= distance;
            });

        trees.visitAround(candidate.foot,
                          [&](PointXZ tree)
                          { clear &= candidate.distanceTo(tree) >= fromTree; });

        chosen.visitAround(candidate.foot,
                           [&](const ArmCandidate& other)
                           { clear &= !candidate.clashesWith(other); });

        return clear;
    }

    const Movement::CollisionWorld& world;
    NearbyItems<PointXZ> trees;
    NearbyItems<const Furniture*> poles;

    eacp::Vector<ArmCandidate> candidates;
    NearbyItems<ArmCandidate> chosen;
    MastArms arms;
};
} // namespace

MastArms planMastArms(const eacp::Vector<World::Tile>& tiles,
                      const Movement::CollisionWorld& world)
{
    return ArmPlanner {tiles, world}.choose();
}
} // namespace blendiny::City
