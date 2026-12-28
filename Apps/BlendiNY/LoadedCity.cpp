#include "LoadedCity.h"

#include <blendiny/Bridges/Bridges.h>
#include <blendiny/City/SolidPosts.h>
#include <blendiny/Landmarks/Landmarks.h>
#include <blendiny/Shapes/SohoBuildings.h>
#include <blendiny/Shapes/TunnelRoads.h>
#include <blendiny/World/AvenueLanesReader.h>
#include <blendiny/World/SohoLanes.h>
#include <blendiny/World/SohoSignals.h>
#include <blendiny/World/TileArchive.h>

using namespace blendiny;

std::shared_ptr<const LoadedCity> LoadedCity::embedded()
{
    auto soho = World::Soho::embedded();
    auto plan = World::CityPlan::embedded();
    auto tiles = World::TileArchive::embedded().loadAll();
    World::addSohoSignals(tiles);

    auto tunnelRoads = Shapes::TunnelRoads {plan.shoreline};

    for (auto& tile: tiles)
        tunnelRoads.add(tile);

    for (auto& tile: tiles)
    {
        tunnelRoads.removeFrom(tile);
        Landmarks::correctSizes(tile.buildings);
        Landmarks::openStreetLevel(tile.buildings);
        Landmarks::addPaving(tile);
    }

    return std::make_shared<const LoadedCity>(tiles,
                                              soho,
                                              Shapes::sohoBuildings(soho, plan),
                                              World::CurbFleet::embedded());
}

LoadedCity::LoadedCity(const eacp::Vector<World::Tile>& tiles,
                       const World::Soho& soho,
                       const eacp::Vector<World::Building>& sohoBuildings,
                       const World::CurbFleet& curbFleet)
    : world(Movement::CollisionWorld::ofCity(tiles, soho, sohoBuildings))
    , pickupStreets(tiles)
    , roadGraph(World::laneTilesWithSoho(tiles),
                World::avenueLanesWithSoho(World::embeddedAvenueLanes(tiles), tiles))
    , sidewalks(tiles, soho, world.getFootprints())
    , trafficSignals(
          City::signalInstancesOf(City::trafficSignalsOf(tiles, roadGraph, world)))
    , streetFurniture(City::streetFurnitureOf(tiles, world))
    , surroundings({world.getGround(),
                    world.getFootprints(),
                    world.getTerrain(),
                    soho,
                    tiles,
                    sohoBuildings})
{
    auto cars = City::parkedCarsOf(tiles, curbFleet, world);
    auto bodies = City::bodiesOf(cars);

    parkedCars = City::carInstancesOf(cars);
    world.setParkedBodies(Movement::ParkedBodies {bodies});

    auto bridges = Bridges::allBridges(world.getTerrain());
    auto streetWalls = Landmarks::allStreetWalls();
    world.setPosts(City::solidPostsOf(tiles, bridges, streetWalls));
    sidewalks.keepOff(bridges, streetWalls, world);
}

std::shared_ptr<const Pedestrians::Crossings> LoadedCity::findCrossings() const
{
    auto tiles = World::TileArchive::embedded().loadAll();
    World::addSohoSignals(tiles);

    return std::make_shared<const Pedestrians::Crossings>(
        tiles, world, sidewalks, World::Soho::embedded());
}

const Render::CarInstance& LoadedCity::getParkedCar(int number) const
{
    auto tile = parkedCars.begin();

    for (; number >= tile->size(); ++tile)
        number -= tile->size();

    return (*tile)[number];
}
