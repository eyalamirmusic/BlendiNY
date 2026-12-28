#pragma once

#include "Vehicle.h"

namespace blendiny::Traffic
{
// Into a Fleet, until the next removal.
using VehicleIndex = int;

// The moving vehicles, in the order they were added.
class Fleet
{
public:
    explicit Fleet(const RoadGraph& graph);

    int size() const { return vehicles.size(); }

    Vehicle& operator[](VehicleIndex index) { return vehicles[index]; }
    const Vehicle& operator[](VehicleIndex index) const { return vehicles[index]; }

    auto begin() { return vehicles.begin(); }
    auto end() { return vehicles.end(); }
    auto begin() const { return vehicles.begin(); }
    auto end() const { return vehicles.end(); }

    // The rearmost first, with those on its twin. Where vehicles were at the last
    // add, removeIf or updateRoads.
    const eacp::Vector<VehicleIndex>& onRoad(RoadIndex road) const
    {
        return vehiclesByRoad[queueByRoad[road]];
    }

    void add(const Vehicle& vehicle);

    template <typename Predicate>
    void removeIf(Predicate&& shouldRemove)
    {
        vehicles.eraseIf(shouldRemove);
        updateRoads();
    }

    // Call once the vehicles have moved.
    void updateRoads();

private:
    void insertOnRoad(VehicleIndex index);

    eacp::Vector<Vehicle> vehicles;

    // The road itself, or the first of two twins.
    eacp::Vector<RoadIndex> queueByRoad;
    eacp::Vector<eacp::Vector<VehicleIndex>> vehiclesByRoad;
    eacp::Vector<RoadIndex> usedRoads;
    int numAdded = 0;
};
} // namespace blendiny::Traffic
