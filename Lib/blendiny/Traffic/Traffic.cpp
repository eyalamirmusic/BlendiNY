#include "Traffic.h"

#include "Following.h"
#include "Indicators.h"

#include <algorithm>
#include <utility>

namespace blendiny::Traffic
{
namespace
{
// Someone in the way is like a standing vehicle: no junction is taken before them.
std::optional<Leader> nearerOf(const std::optional<Leader>& leader,
                               const MotionPlan& walkerPlan)
{
    auto isWalkerNearer =
        walkerPlan.room < (leader ? leader->gap : MotionPlan::unlimited);

    return isWalkerNearer ? Leader {.gap = walkerPlan.room, .speed = 0.0} : leader;
}

// A leader that drives on leaves the vehicle behind the player's car.
std::optional<Leader> nearerOf(const std::optional<Leader>& leader,
                               const PlayerCarAhead& player)
{
    if (!player.roomToStand)
        return leader;

    auto isPlayerNearer = !leader || leader->speed >= Junctions::slowLeaderSpeed
                          || *player.roomToStand < leader->gap;

    return isPlayerNearer ? Leader {.gap = *player.roomToStand, .speed = 0.0}
                          : leader;
}
} // namespace

Traffic::Traffic(const RoadGraph& graph,
                 const World::Terrain& terrainToUse,
                 double reach)
    : terrain(terrainToUse)
    , fleet(graph)
    , dispatch(graph, reach)
    , junctions(dispatch.getActiveRoads())
    , merges(dispatch.getActiveRoads(), terrainToUse)
{
}

void Traffic::update(const Viewer& viewer,
                     double citySeconds,
                     double seconds,
                     const std::optional<PlayerCar>& playerCar)
{
    // Lets a frame of exactly one step take that step.
    constexpr auto roundingError = 1.0e-9;
    secondsToStep += std::clamp(seconds, 0.0, maxSecondsPerUpdate);
    lastPlayerCar = playerCar;

    while (secondsToStep >= stepSeconds - roundingError)
    {
        secondsToStep = std::max(0.0, secondsToStep - stepSeconds);
        step(viewer, playerCar, citySeconds - secondsToStep);
    }

    updateAppearances(citySeconds);
}

void Traffic::step(const Viewer& viewer,
                   const std::optional<PlayerCar>& playerCar,
                   double citySeconds)
{
    if (!leaving.empty())
        fleet.removeIf([this](const Vehicle& vehicle)
                       { return leaving.contains(vehicle.number); });

    leaving.clear();
    dispatch.update(fleet, viewer, stepSeconds, playerCar, placesToKeepFree);
    forgetVanished();
    junctions.beginStep(fleet, citySeconds, stepSeconds);
    merges.beginStep(fleet, stepSeconds, bystandersOf(viewer, playerCar));
    plans.clear();
    moves.clear();

    for (auto index = 0; index < fleet.size(); ++index)
        plans.add(planFor(index, viewer, playerCar));

    for (auto index = 0; index < fleet.size(); ++index)
        advance(index);

    fleet.updateRoads();
}

eacp::Vector<Bystander>
    Traffic::bystandersOf(const Viewer& viewer,
                          const std::optional<PlayerCar>& playerCar) const
{
    auto bystanders = eacp::Vector<Bystander> {};

    if (viewer.isOnFoot)
        bystanders.add(personAt(viewer));

    if (playerCar)
        bystanders.add({.body = *playerCar});

    for (auto& other: displaced)
        bystanders.add({.body = other.body, .number = other.number});

    for (auto& car: obstacles)
        bystanders.add({.body = car});

    return bystanders;
}

MotionPlan Traffic::planFor(VehicleIndex index,
                            const Viewer& viewer,
                            const std::optional<PlayerCar>& playerCar)
{
    auto& vehicle = fleet[index];
    auto leader = findLeader(fleet, getActiveRoads(), index);
    auto walkerPlan = planForWalker(vehicle, viewer);
    auto plan = planBehind(vehicle, leader);
    auto obstacle = nearerOf(leader, walkerPlan);
    limitForCorner(plan, vehicle, getActiveRoads());
    merges.plan(fleet, index, plan);

    auto yieldTo = [&](const PlayerCar& car)
    {
        if (auto ahead = findPlayerCar(fleet, getActiveRoads(), terrain, index, car))
        {
            auto planBehindCar = planBehind(vehicle, ahead->leader);
            plan.limitRoom(planBehindCar.room);
            plan.limitSpeed(planBehindCar.speed);
            obstacle = nearerOf(obstacle, *ahead);
        }
    };

    if (playerCar)
        yieldTo(*playerCar);

    // Displaced ones ignore each other, or two could wait for each other forever.
    if (!displaced.empty() && findDisplaced(vehicle.number) == nullptr)
    {
        auto pose = getActiveRoads().getGraph().poseAt(vehicle.place);

        for (auto& other: displaced)
            if (isWithinSightOf(pose, other.body))
                yieldTo(other.body);
    }

    if (!obstacles.empty())
    {
        auto pose = getActiveRoads().getGraph().poseAt(vehicle.place);

        for (auto& car: obstacles)
            if (isWithinSightOf(pose, car))
                yieldTo(car);
    }

    junctions.plan(fleet, index, obstacle, plan);
    plan.limitRoom(walkerPlan.room);
    plan.limitSpeed(walkerPlan.speed);

    for (auto& crossing: crossingsInUse)
        limitForCrossing(plan, vehicle, getActiveRoads(), crossing);

    return plan;
}

MotionPlan Traffic::planForWalker(const Vehicle& vehicle, const Viewer& viewer) const
{
    auto plan = MotionPlan {};

    if (viewer.isOnFoot)
    {
        auto pose = getActiveRoads().getGraph().poseAt(vehicle.place);
        auto height = roadSlopeAt(terrain, pose).height;
        limitForWalker(plan, vehicle, pose, height, viewer);

        if (vehicle.isMerging)
            limitForWalkerWhileMerging(
                plan, vehicle, getActiveRoads(), terrain, viewer);
    }

    return plan;
}

void Traffic::advance(VehicleIndex index)
{
    auto& vehicle = fleet[index];

    if (auto* off = displacedWith(vehicle.number))
    {
        followBody(vehicle, *off, plans[index], getActiveRoads(), stepSeconds);
        moves.add({vehicle.place, 0.0});
        return;
    }

    auto start = vehicle.place;
    auto metresBefore = vehicle.metresTravelled;

    drive(vehicle, plans[index], getActiveRoads(), stepSeconds);
    moves.add({start, vehicle.metresTravelled - metresBefore});
}

void Traffic::displace(int number, const PlayerCar& body)
{
    auto index = indexOf(number);

    if (!index)
        return;

    auto* off = displacedWith(number);

    if (off == nullptr)
    {
        auto& vehicle = fleet[*index];
        off = &displaced.create();
        off->number = number;
        off->body = body;
        followBody(vehicle, *off, getActiveRoads());
        moves[*index] = {vehicle.place, 0.0};
        fleet.updateRoads();
    }

    off->body = body;
    showBody(appearances[*index], *off, terrain);
}

bool Traffic::rejoin(int number)
{
    auto index = indexOf(number);
    auto* off = displacedWith(number);

    if (!index || off == nullptr)
        return false;

    auto& vehicle = fleet[*index];
    followBody(vehicle, *off, getActiveRoads());

    // The step that would have brought it to where it is now.
    auto metres = vehicle.speed * stepSeconds;
    auto metresShown = vehicle.speed * secondsToStep;

    if (vehicle.place.distance < metresShown)
        return false;

    auto start = getActiveRoads().advance(vehicle.place, -metresShown);
    auto rejoined = vehicle;
    rejoined.place = getActiveRoads().advance(start, metres);
    rejoined.metresTravelled += metres - metresShown;

    if (isInsideJunction(rejoined, getActiveRoads().getGraph())
        || isBetweenLanes(rejoined, getActiveRoads().getGraph()))
        return false;

    moves[*index] = {start, metres};
    vehicle = rejoined;
    fleet.updateRoads();

    displaced.eraseIf([&](const DisplacedVehicle& other)
                      { return other.number == number; });
    return true;
}

void Traffic::setObstacles(eacp::Vector<PlayerCar> newObstacles)
{
    obstacles = std::move(newObstacles);
    collectPlacesToKeepFree();
}

void Traffic::setCrossingsInUse(eacp::Vector<CrossingInUse> newCrossings)
{
    crossingsInUse = std::move(newCrossings);
    collectPlacesToKeepFree();
}

void Traffic::collectPlacesToKeepFree()
{
    placesToKeepFree = obstacles;

    for (auto& crossing: crossingsInUse)
        placesToKeepFree.add(obstacleOn(crossing));
}

bool Traffic::isClear(const CrossingInUse& crossing) const
{
    auto isCarClear = [&](const PlayerCar& car)
    { return canStopBefore(car, crossing); };

    auto isVehicleClear = [&](const Vehicle& vehicle)
    {
        if (auto* off = findDisplaced(vehicle.number))
            return isCarClear(off->body);

        return canStopBefore(vehicle, getActiveRoads(), crossing);
    };

    return (!lastPlayerCar || isCarClear(*lastPlayerCar))
           && std::ranges::all_of(obstacles, isCarClear)
           && std::ranges::all_of(fleet, isVehicleClear);
}

void Traffic::setSpeed(int number, double metresPerSecond)
{
    if (auto index = indexOf(number))
        fleet[*index].speed = metresPerSecond;
}

const DisplacedVehicle* Traffic::findDisplaced(int number) const
{
    auto found = std::ranges::find(displaced, number, &DisplacedVehicle::number);
    return found != displaced.end() ? &*found : nullptr;
}

DisplacedVehicle* Traffic::displacedWith(int number)
{
    auto found = std::ranges::find(displaced, number, &DisplacedVehicle::number);
    return found != displaced.end() ? &*found : nullptr;
}

std::optional<VehicleIndex> Traffic::indexOf(int number) const
{
    // The fleet numbers its vehicles in order.
    auto found = std::ranges::lower_bound(fleet, number, {}, &Vehicle::number);

    if (found == fleet.end() || found->number != number)
        return {};

    return (VehicleIndex) (found - fleet.begin());
}

void Traffic::forgetVanished()
{
    if (!displaced.empty())
        displaced.eraseIf([this](const DisplacedVehicle& vehicle)
                          { return !indexOf(vehicle.number); });
}

void Traffic::updateAppearances(double citySeconds)
{
    appearances.clear();

    for (auto index = 0; index < fleet.size(); ++index)
    {
        auto& appearance = appearances.add(appearanceAt(index, citySeconds));

        if (auto* off = findDisplaced(fleet[index].number))
            showBody(appearance, *off, terrain);
    }
}

VehicleAppearance Traffic::appearanceAt(VehicleIndex index, double citySeconds) const
{
    auto& vehicle = fleet[index];
    auto& roads = getActiveRoads();
    auto [start, metres] = moves[index];
    auto metresDriven = metres * std::min(1.0, secondsToStep / stepSeconds);

    auto shown = Vehicle {};
    shown.kind = vehicle.kind;
    shown.place = roads.advance(start, metresDriven);
    shown.metresTravelled = vehicle.metresTravelled - metres + metresDriven;
    shown.brakeLampSeconds = vehicle.brakeLampSeconds;
    shown.number = vehicle.number;

    auto appearance = appearanceOf(shown, roads.getGraph(), terrain);
    appearance.indicator = litIndicatorOf(shown, roads, citySeconds);
    return appearance;
}
} // namespace blendiny::Traffic
