#pragma once

#include <blendiny/City/ParkedCars.h>
#include <blendiny/City/StreetFurniture.h>
#include <blendiny/City/TrafficSignals.h>
#include <blendiny/Movement/Boarding.h>
#include <blendiny/Movement/CollisionWorld.h>
#include <blendiny/Pedestrians/Crossings.h>
#include <blendiny/Pedestrians/SidewalkRoutes.h>
#include <blendiny/Surroundings/CitySurroundings.h>
#include <blendiny/Traffic/RoadGraph.h>

#include <memory>

// What walking, driving, the cars, the people and the city's sound need of the city's
// data, loaded once. Safe to query from several threads at once.
class LoadedCity
{
public:
    using ParkedCarTiles = eacp::Vector<eacp::Vector<blendiny::Render::CarInstance>>;
    using SignalTiles = eacp::Vector<eacp::Vector<blendiny::Render::SignalInstance>>;
    using FurnitureTiles =
        eacp::Vector<eacp::Vector<blendiny::Render::StreetObject>>;

    // Slow, but safe to call from any thread.
    static std::shared_ptr<const LoadedCity> embedded();

    LoadedCity(const eacp::Vector<blendiny::World::Tile>& tiles,
               const blendiny::World::Soho& soho,
               const eacp::Vector<blendiny::World::Building>& sohoBuildings,
               const blendiny::World::CurbFleet& curbFleet);

    LoadedCity(const LoadedCity&) = delete;
    LoadedCity& operator=(const LoadedCity&) = delete;

    const blendiny::Movement::CollisionWorld& getWorld() const { return world; }

    const blendiny::Movement::PickupStreets& getPickupStreets() const
    {
        return pickupStreets;
    }

    const blendiny::Surroundings::CitySurroundings& getSurroundings() const
    {
        return surroundings;
    }

    // One list per tile that has any.
    const ParkedCarTiles& getParkedCars() const { return parkedCars; }

    // Counts from 0 through all the tiles, as the ids of their bodies do from 1.
    const blendiny::Render::CarInstance& getParkedCar(int number) const;

    const blendiny::Traffic::RoadGraph& getRoadGraph() const { return roadGraph; }

    const blendiny::Pedestrians::SidewalkRoutes& getSidewalks() const
    {
        return sidewalks;
    }

    // Slow, so not part of what is loaded, but safe to call from any thread.
    std::shared_ptr<const blendiny::Pedestrians::Crossings> findCrossings() const;

    // One list per tile that has any.
    const SignalTiles& getTrafficSignals() const { return trafficSignals; }

    // One list per tile that has any.
    const FurnitureTiles& getStreetFurniture() const { return streetFurniture; }

private:
    blendiny::Movement::CollisionWorld world;
    blendiny::Movement::PickupStreets pickupStreets;
    ParkedCarTiles parkedCars;
    blendiny::Traffic::RoadGraph roadGraph;
    blendiny::Pedestrians::SidewalkRoutes sidewalks;
    SignalTiles trafficSignals;
    FurnitureTiles streetFurniture;

    // Refers to the world.
    blendiny::Surroundings::CitySurroundings surroundings;
};
