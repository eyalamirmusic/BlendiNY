#include "Fleet.h"

#include <algorithm>

namespace blendiny::Traffic
{
Fleet::Fleet(const RoadGraph& graph)
    : vehiclesByRoad(graph.getRoads().size())
{
    for (auto index = 0; index < graph.getRoads().size(); ++index)
        queueByRoad.add(graph[index].isSecondTwin ? *graph[index].twin : index);
}

void Fleet::add(const Vehicle& vehicle)
{
    vehicles.add(vehicle);
    vehicles.back().number = numAdded++;
    insertOnRoad(vehicles.size() - 1);
}

void Fleet::updateRoads()
{
    for (auto road: usedRoads)
        vehiclesByRoad[road].clear();

    usedRoads.clear();

    for (auto index = 0; index < vehicles.size(); ++index)
        insertOnRoad(index);
}

void Fleet::insertOnRoad(VehicleIndex index)
{
    auto place = vehicles[index].place;
    auto queue = queueByRoad[place.road];
    auto& onRoad = vehiclesByRoad[queue];

    if (onRoad.empty())
        usedRoads.add(queue);

    auto isFurther = [this](double distance, VehicleIndex other)
    { return distance < vehicles[other].place.distance; };

    auto next =
        std::upper_bound(onRoad.begin(), onRoad.end(), place.distance, isFurther);
    onRoad.insert((int) (next - onRoad.begin()), index);
}
} // namespace blendiny::Traffic
