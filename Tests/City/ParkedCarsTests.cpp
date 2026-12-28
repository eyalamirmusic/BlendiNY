#include <blendiny/City/ParkedCars.h>
#include <blendiny/Traffic/VehicleKinds.h>
#include <blendiny/World/Angles.h>
#include <blendiny/World/CityPlan.h>
#include <blendiny/World/Surface.h>
#include <blendiny/World/TileArchive.h>

#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ParkedCarsTests
{
using namespace nano;
using namespace blendiny;
using City::ParkedCars;
using Traffic::VehicleAppearance;
using Traffic::VehicleModel;
using Traffic::VehicleShell;
using World::PointXZ;
using World::TileKey;

using Tiles = eacp::Vector<World::Tile>;

constexpr auto laneId = 7;

// East of the terrain's grid, where its height is 0.
constexpr auto flatTile = TileKey {25, 0};
constexpr auto tileToTheEast = TileKey {26, 0};
constexpr auto laneStart = PointXZ {4010.f, 100.f};
constexpr auto eastwards = std::numbers::pi_v<float> / 2.f;

World::TrafficLane laneFrom(int id, PointXZ start)
{
    auto lane = World::TrafficLane {};
    lane.id = id;
    lane.path = {start, {start.x + 140.f, start.z}};
    return lane;
}

World::Tile tileWithRoad(TileKey key)
{
    auto road = World::GroundLayer {};
    road.surface = (int) World::Surface::Asphalt;
    road.points = {{0.f, 90.f}, {160.f, 90.f}, {160.f, 110.f}, {0.f, 110.f}};
    road.triangleIndices = {0, 2, 1, 0, 3, 2};

    auto tile = World::Tile {};
    tile.key = key;
    tile.ground = {road};
    return tile;
}

// The road goes on into the next tile.
Tiles tilesWith(const World::TrafficLane& lane)
{
    auto tiles = Tiles {tileWithRoad(flatTile), tileWithRoad(tileToTheEast)};
    tiles[0].trafficLanes = {lane};
    return tiles;
}

World::ParkedCar surveyedCar(float along, VehicleShell shell)
{
    return {.position = {along, 3.f},
            .yaw = eastwards,
            .shell = (int) shell,
            .colour = 0x102b46};
}

World::CurbFleet surveyOf(const World::TrafficLane& lane,
                          const eacp::Vector<World::ParkedCar>& cars)
{
    auto survey = World::CurbFleet {};
    survey.groups[lane.id] = {World::laneChecksum(lane.path[0]), cars};
    return survey;
}

ParkedCars park(const Tiles& tiles, const World::CurbFleet& survey)
{
    auto world = Movement::CollisionWorld {Movement::GroundLevels {tiles},
                                           Movement::Footprints {tiles},
                                           World::Terrain::embedded()};
    return City::parkedCarsOf(tiles, survey, world);
}

int numCarsIn(const ParkedCars& tiles)
{
    auto count = 0;

    for (auto& [key, cars]: tiles)
        count += cars.size();

    return count;
}

auto tSurveyed = test("ParkedCars/surveyedCarsStandOnTheRoadAsSurveyed") = []
{
    constexpr auto roadHeight = -0.145f;

    auto lane = laneFrom(laneId, laneStart);
    auto survey = surveyOf(lane,
                           {surveyedCar(20.f, VehicleShell::Estate),
                            surveyedCar(40.f, VehicleShell::ParcelTruck),
                            surveyedCar(60.f, VehicleShell::LoadingTruck)});
    auto tiles = park(tilesWith(lane), survey);
    auto& cars = tiles.at(flatTile);

    check(numCarsIn(tiles) == 3);
    check(cars[0].position == PointXZ {4030.f, 103.f});
    check(cars[0].height == roadHeight);
    check(cars[0].forward.x > 0.999f);
    check(std::abs(cars[0].forward.z) < 0.001f);
    check(cars[0].kind.paint == Traffic::VehiclePaint {0x10, 0x2b, 0x46});

    check(cars[0].kind.model == VehicleModel::Estate);
    check(cars[0].kind.shell == VehicleShell::Estate);
    check(cars[1].kind.model == VehicleModel::Truck);
    check(cars[1].kind.shell == VehicleShell::ParcelTruck);
    check(cars[2].kind.model == VehicleModel::Truck);
    check(cars[2].kind.shell == VehicleShell::LoadingTruck);
};

auto tTiles = test("ParkedCars/carsBelongToTheTileTheyStandIn") = []
{
    auto lane = laneFrom(laneId, laneStart);
    auto survey = surveyOf(lane,
                           {surveyedCar(20.f, VehicleShell::Saloon),
                            surveyedCar(155.f, VehicleShell::Saloon)});
    auto tiles = park(tilesWith(lane), survey);

    check((int) tiles.size() == 2);
    check(tiles.at(flatTile).size() == 1);
    check(tiles.at(tileToTheEast).size() == 1);
};

auto tBuildings = test("ParkedCars/noneStandsInABuilding") = []
{
    auto lane = laneFrom(laneId, laneStart);
    lane.stalls = {{{4031.f, 97.f}, eastwards}, {{4060.f, 97.f}, eastwards}};
    auto survey = surveyOf(lane,
                           {surveyedCar(20.f, VehicleShell::Saloon),
                            surveyedCar(50.f, VehicleShell::Saloon)});

    auto building = World::Building {};
    building.outline = {
        {4025.f, 90.f}, {4035.f, 90.f}, {4035.f, 110.f}, {4025.f, 110.f}};

    auto tiles = tilesWith(lane);
    tiles[0].buildings = {building};
    auto cars = park(tiles, survey).at(flatTile);

    check(cars.size() == 2);
    check(cars[0].position.x == 4060.f);
    check(cars[1].position.x == 4060.f);
};

auto tPavement = test("ParkedCars/stallsOffTheRoadStayEmpty") = []
{
    auto lane = laneFrom(laneId, laneStart);
    lane.stalls = {{{4030.f, 85.f}, eastwards}, {{4030.f, 97.f}, eastwards}};
    auto cars = park(tilesWith(lane), {}).at(flatTile);

    check(cars.size() == 1);
    check(cars[0].position == PointXZ {4030.f, 97.f});
};

auto tStalls = test("ParkedCars/stallsFillWhereTheSurveyLeavesThemFree") = []
{
    auto lane = laneFrom(laneId, laneStart);
    lane.stalls = {{{4030.f, 97.f}, eastwards},
                   {{4051.f, 103.f}, eastwards},
                   {{4070.f, 97.f}, eastwards}};
    auto survey = surveyOf(lane, {surveyedCar(40.f, VehicleShell::Saloon)});
    auto cars = park(tilesWith(lane), survey).at(flatTile);

    auto random = Traffic::LaneRandom {laneId};
    auto drawNext = [&]
    {
        return Traffic::drawVehicleKind(
            random, Traffic::VehicleMix::Parked, laneStart);
    };

    auto firstKind = drawNext();
    drawNext();
    auto thirdKind = drawNext();

    check(cars.size() == 3);
    check(cars[0].kind.paint == Traffic::VehiclePaint {0x10, 0x2b, 0x46});
    check(cars[1].position == PointXZ {4030.f, 97.f});
    check(cars[1].kind == firstKind);
    check(cars[2].position == PointXZ {4070.f, 97.f});
    check(cars[2].kind == thirdKind);
};

auto tDelivery = test("ParkedCars/aStallCanAskForADeliveryVehicle") = []
{
    auto lane = laneFrom(laneId, laneStart);
    lane.stalls = {{{4030.f, 97.f}, eastwards, (int) VehicleShell::Van},
                   {{4050.f, 97.f}, eastwards, (int) VehicleShell::LoadingTruck},
                   {{4070.f, 97.f}, eastwards}};
    auto cars = park(tilesWith(lane), {}).at(flatTile);

    auto random = Traffic::LaneRandom {laneId};
    auto drawNext = [&]
    {
        return Traffic::drawVehicleKind(
            random, Traffic::VehicleMix::Parked, laneStart);
    };

    drawNext();
    drawNext();

    check(cars.size() == 3);
    check(cars[0].kind.model == VehicleModel::Van);
    check(cars[0].kind.shell == VehicleShell::Van);
    check(cars[1].kind.model == VehicleModel::Truck);
    check(cars[1].kind.shell == VehicleShell::LoadingTruck);
    check(cars[2].kind == drawNext());
};

auto tInstances = test("ParkedCars/instancesHaveTheirLampsOff") = []
{
    auto lane = laneFrom(laneId, laneStart);
    auto survey = surveyOf(lane,
                           {surveyedCar(20.f, VehicleShell::TaxiSuv),
                            surveyedCar(155.f, VehicleShell::Van)});
    auto tiles = City::carInstancesOf(park(tilesWith(lane), survey));

    auto stateOf = [](const Render::CarInstance& car)
    { return (unsigned) car.anglesAndState.values[3]; };

    check(tiles.size() == 2);
    check(stateOf(tiles[0][0])
          == ((unsigned) VehicleShell::TaxiSuv | Render::CarState::isTaxi));
    check(stateOf(tiles[1][0]) == (unsigned) VehicleShell::Van);
};

Tiles withoutStalls(Tiles tiles)
{
    for (auto& tile: tiles)
        for (auto& lane: tile.trafficLanes)
            lane.stalls.clear();

    return tiles;
}

bool isInTile(const VehicleAppearance& car, TileKey key)
{
    auto [x, z] = key.origin();
    auto size = (float) TileKey::sizeInMetres;

    return car.position.x >= x && car.position.x <= x + size && car.position.z >= z
           && car.position.z <= z + size;
}

auto tCity = test("ParkedCars/theWholeCityIsParked") = []
{
    constexpr auto numSurveyedInSoho = 286;
    constexpr auto numSurveyed = 34995 + numSurveyedInSoho;
    constexpr auto numBehindPosts = 4;
    constexpr auto numSurveyedInBuildings = 22;
    constexpr auto numStallsInSoho = 131;

    // Of 13332: 11 are in buildings, 2 off the road, 21 taken by the survey and 4 on
    // Broadway's added lanes.
    constexpr auto numStallsUsed = 13294;

    auto archived = World::TileArchive::embedded().loadAll();
    auto survey = World::CurbFleet::embedded();
    auto world =
        Movement::CollisionWorld::ofCity(archived, World::CityPlan::embedded());
    auto tiles = City::parkedCarsOf(archived, survey, world);

    auto numInBuildings = 0;
    auto numInOtherTiles = 0;
    auto numOffTheRoad = 0;
    auto numRestyled = 0;

    for (auto& [key, cars]: tiles)
    {
        for (auto& car: cars)
        {
            numInBuildings += world.getFootprints().contains(car.position);
            numInOtherTiles += !isInTile(car, key);
            numOffTheRoad += !world.isRoad(car.position);
            numRestyled +=
                car.look.shell != car.kind.shell || car.look.paint != car.kind.paint;
        }
    }

    eacp::LOG(numRestyled, " parked cars look unlike their kind");

    auto numCars = numCarsIn(tiles);
    auto numWithoutTheTilesStalls =
        numCarsIn(City::parkedCarsOf(withoutStalls(archived), survey, world));

    check(numWithoutTheTilesStalls
          == numSurveyed - numBehindPosts - numSurveyedInBuildings
                 + numStallsInSoho);
    check(numCars - numWithoutTheTilesStalls == numStallsUsed);
    check(numInBuildings == 0);
    check(numInOtherTiles == 0);
    check(numOffTheRoad == 0);
};
} // namespace ParkedCarsTests
