#include "PlayerCar.h"

#include "PlanBox.h"
#include "VehicleAppearance.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Traffic
{
namespace
{
constexpr auto margin = 0.095;
constexpr auto heightRange = 2.55;

constexpr auto gapInLine = 2.12;
constexpr auto gapAcross = 0.92;
constexpr auto inLineCosine = 0.966;
constexpr auto inLineSideways = 1.34;

constexpr auto crawlingSpeed = 1.35;
constexpr auto queueGap = 1.84;

constexpr auto farthestLook = 42.0;

// Far enough to see from a stop line whether the way out of the junction is free.
constexpr auto farthestLookForExit = 60.0;
constexpr auto maxSuccessorsToCar = 12;

constexpr auto crossingSpeed = 1.1;
constexpr auto longestPrediction = 1.02;
constexpr auto slowestApproach = 3.0;

constexpr auto parkedSpeed = 0.32;
constexpr auto alongsideReach = 3.6;
constexpr auto closestAlongside = -0.023;
constexpr auto widestAlongside = 0.18;

constexpr auto sampleSpacing = 0.4;
constexpr auto numRefinements = 7;

using Plan::Box;
using Plan::Vector;

Box boxOf(const PlayerCar& car)
{
    return {car.position, car.forward, car.length / 2.0, car.width / 2.0};
}

double lookAhead(double vehicleSpeed, double playerSpeed)
{
    if (playerSpeed < crawlingSpeed)
        return farthestLookForExit;

    return std::min(farthestLook,
                    7.0 + 0.68 * vehicleSpeed + vehicleSpeed * vehicleSpeed / 5.4);
}

// Where the player's car first gets in the way of one vehicle.
class Path
{
public:
    Path(const Vehicle& vehicleToMove,
         const ActiveRoads& roadsToFollow,
         const World::Terrain& terrainToUse,
         const PlayerCar& car)
        : vehicle(vehicleToMove)
        , roads(roadsToFollow)
        , terrain(terrainToUse)
        , player(boxOf(car))
        , playerVelocity(car.velocity)
        , playerHeight(car.roadHeight)
        , start(vehicleAt(0.0))
        , isCrossing(isPlayerCrossing())
        , clearance(isAlongside() ? 0.0 : margin)
    {
    }

    // Metres it can move before the two touch.
    std::optional<double> metresToTouch() const
    {
        if (touchesAt(0.0))
        {
            // It may always drive away from a car at its back.
            auto isBehind = (player.centre - start.centre).dot(start.forward) < 0.0;
            return isBehind ? std::nullopt : std::optional {0.0};
        }

        auto reach = lookAhead(vehicle.speed, playerVelocity.length());
        auto metres = metresSurelyFreeAt(0.0);
        auto free = 0.0;

        while (metres <= reach && isOnRoad(metres))
        {
            if (touchesAt(metres))
                return refined(free, metres);

            free = metres;
            metres += metresSurelyFreeAt(metres);
        }

        return {};
    }

    Box vehicleAt(double metres) const
    {
        auto pose = poseAt(metres);
        auto size = vehicle.size();
        return {pose.position, pose.direction, size.length / 2.0, size.width / 2.0};
    }

private:
    RoadPose poseAt(double metres) const
    {
        return roads.getGraph().poseAt(roads.advance(vehicle.place, metres));
    }

    bool isOnRoad(double metres) const
    {
        auto place = roads.advance(vehicle.place, metres);
        return place.distance < roads.getGraph()[place.road].length;
    }

    bool isPlayerCrossing() const
    {
        auto offset = player.centre - start.centre;
        auto closing = start.forward.cross(playerVelocity);

        return std::abs(closing) > crossingSpeed && offset.dot(start.forward) > 0.0
               && start.forward.cross(offset) * closing < 0.0;
    }

    // Beside a parked car the margin would hold up a vehicle that has room to pass.
    bool isAlongside() const
    {
        auto offset = player.centre - start.centre;
        auto side = Vector {-start.forward.z, start.forward.x};
        auto sideways =
            std::abs(offset.dot(side)) - start.halfWidth - player.reachAlong(side);

        return playerVelocity.length() < parkedSpeed
               && std::abs(offset.dot(start.forward))
                      < start.halfLength + alongsideReach
               && sideways >= closestAlongside && sideways < widestAlongside;
    }

    Box predictedPlayer(double metres) const
    {
        auto seconds = std::min(longestPrediction,
                                metres / std::max(slowestApproach, vehicle.speed));
        auto predicted = player;
        predicted.centre = player.centre + playerVelocity * seconds;
        return predicted;
    }

    double metresSurelyFreeAt(double metres) const
    {
        auto reach = start.radius() + player.radius() + 2.0 * margin;

        if (isCrossing)
            reach += longestPrediction * playerVelocity.length();

        auto distance = (Vector {poseAt(metres).position} - player.centre).length();
        return std::max(sampleSpacing, distance - reach);
    }

    bool touchesAt(double metres) const
    {
        auto box = vehicleAt(metres);
        auto touches =
            doTouch(box, player, clearance)
            || (isCrossing && doTouch(box, predictedPlayer(metres), clearance));

        return touches && isLevelWithPlayer(metres);
    }

    bool isLevelWithPlayer(double metres) const
    {
        auto height = roadSlopeAt(terrain, poseAt(metres)).height;
        return std::abs((double) height - playerHeight) < heightRange;
    }

    double refined(double free, double touching) const
    {
        for (auto count = 0; count < numRefinements; ++count)
        {
            auto middle = (free + touching) / 2.0;
            (touchesAt(middle) ? touching : free) = middle;
        }

        return free;
    }

    const Vehicle& vehicle;
    const ActiveRoads& roads;
    const World::Terrain& terrain;
    Box player;
    Vector playerVelocity;
    double playerHeight;
    Box start;
    bool isCrossing;
    double clearance;
};

bool isInLine(const Box& vehicle, const Box& player)
{
    auto offset = vehicle.centre - player.centre;

    return vehicle.forward.dot(player.forward) > inLineCosine
           && std::abs(player.forward.cross(offset)) < inLineSideways;
}

// The road that vehicles ahead take once they stand, up to a distance on the path.
double queueAhead(const Fleet& fleet,
                  const ActiveRoads& roads,
                  VehicleIndex follower,
                  double metres)
{
    auto place = fleet[follower].place;
    auto end = place.distance + metres;
    auto queue = 0.0;

    for (auto [road, start]: roads.walk(place.road, maxSuccessorsToCar, end))
    {
        for (auto index: fleet.onRoad(road))
        {
            auto distance = start + fleet[index].place.distance;

            if (index != follower && distance > place.distance && distance < end)
                queue += fleet[index].size().length + queueGap;
        }
    }

    return queue;
}
} // namespace

std::optional<PlayerCarAhead> findPlayerCar(const Fleet& fleet,
                                            const ActiveRoads& roads,
                                            const World::Terrain& terrain,
                                            VehicleIndex follower,
                                            const PlayerCar& car)
{
    auto& vehicle = fleet[follower];
    auto path = Path {vehicle, roads, terrain, car};
    auto metres = path.metresToTouch();

    if (!metres)
        return {};

    auto touching = path.vehicleAt(*metres);
    auto velocity = Vector {car.velocity};
    auto gap = isInLine(touching, boxOf(car)) ? gapInLine : gapAcross;

    auto ahead = PlayerCarAhead {};
    ahead.leader = {.gap = std::max(0.0, *metres - gap),
                    .speed = std::max(0.0, touching.forward.dot(velocity))};

    if (velocity.length() < crawlingSpeed)
        ahead.roomToStand =
            ahead.leader.gap
            - queueAhead(fleet, roads, follower, *metres + touching.halfLength);

    return ahead;
}

bool isInTheWay(const PlayerCar& car, const RoadPose& pose, const VehicleSize& size)
{
    auto place = Box {pose.position,
                      pose.direction,
                      size.length / 2.0 + gapInLine,
                      size.width / 2.0};

    return doTouch(place, boxOf(car), margin);
}
} // namespace blendiny::Traffic
