#include "CityTraffic.h"

#include <cmath>
#include <utility>

using namespace blendiny;

CityTraffic::Scene::Scene(std::shared_ptr<const LoadedCity> cityToUse)
    : city(std::move(cityToUse))
    , world(std::make_shared<Movement::CollisionWorld>(city->getWorld()))
    , traffic(city->getRoadGraph(), city->getWorld().getTerrain())
    , struck(*world)
    , movedParkedCars(city)
{
    world->getParkedBodies().letThemMove();
}

void CityTraffic::start(std::shared_ptr<const LoadedCity> city)
{
    scene.emplace(std::move(city));
}

void CityTraffic::update(const Traffic::Viewer& viewer,
                         double seconds,
                         const Movement::Car* playerCar)
{
    auto passed = clock.advance(seconds);

    if (!scene)
        return;

    auto player = std::optional<Traffic::PlayerCar> {};

    if (playerCar != nullptr)
        player = playerCarOf(*playerCar, scene->city->getWorld().getTerrain());

    scene->traffic.update(viewer, clock.getSeconds(), passed, player);
    bodies = bodiesOf(scene->traffic);
    scene->struck.advance(scene->traffic, bodies, playerCar, passed);
    updateParkedCars();
    collectCars();
}

void CityTraffic::setCrossingsInUse(eacp::Vector<Traffic::CrossingInUse> crossings)
{
    if (scene)
        scene->traffic.setCrossingsInUse(std::move(crossings));
}

void CityTraffic::strike(std::span<const Movement::Body> pushed)
{
    if (!scene || pushed.empty())
        return;

    scene->struck.strike(scene->traffic, bodies, pushed);
    updateParkedCars();
    collectCars();
}

void CityTraffic::putBackParkedCars(const Sight& sight)
{
    if (!scene)
        return;

    auto& world = *scene->world;

    for (auto& car: scene->struck.stuckCars())
        if (!sight.canSee(car, world.getTerrain()))
            scene->traffic.remove(vehicleNumberOf(car));

    if (scene->movedParkedCars.getNumbers().empty())
        return;

    putBackUnseen(world, bodies, sight);

    // A struck car can stand in the place of the one that lies in its lane. Then both
    // would wait forever.
    for (auto& car: scene->struck.standingCars())
        if (isInParkingPlace(car, world) && !sight.canSee(car, world.getTerrain()))
            scene->traffic.remove(vehicleNumberOf(car));

    updateParkedCars();
    collectCars();
}

void CityTraffic::updateParkedCars()
{
    if (scene->movedParkedCars.update(*scene->world))
        scene->traffic.setObstacles(scene->movedParkedCars.getObstacles());
}

void CityTraffic::collectCars()
{
    cars.clear();

    for (auto& car: scene->traffic.getAppearances())
        cars.add(Render::CarInstance::from(car, Render::CarLamps::On));

    cars.addFrom(scene->movedParkedCars.getCars());
}

void CityTraffic::simulate(const Traffic::Viewer& viewer,
                           double seconds,
                           const Movement::Car* playerCar)
{
    constexpr auto step = Traffic::Traffic::stepSeconds;
    auto steps = std::llround(seconds / step);
    update(viewer, 0.0, playerCar);

    for (auto i = 0LL; i < steps; ++i)
        update(viewer, step, playerCar);
}
