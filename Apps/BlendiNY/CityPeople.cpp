#include "CityPeople.h"

#include "TrafficBodies.h"

#include <blendiny/Render/PersonInstance.h>

#include <utility>

using namespace blendiny;

void CityPeople::start(std::shared_ptr<const LoadedCity> cityToUse)
{
    crossingWalkers.reset();
    crossings.reset();
    city = std::move(cityToUse);
    stepsAside.emplace(city->getSidewalks(), city->getWorld());
    pushedPeople.emplace(city->getWorld());
    touchedPeople = {};
    people.clear();
}

void CityPeople::setCrossings(
    std::shared_ptr<const Pedestrians::Crossings> newCrossings)
{
    crossingWalkers.reset();
    crossings = std::move(newCrossings);
    crossingWalkers.emplace(*crossings, city->getWorld().getTerrain());
}

void CityPeople::update(const Pedestrians::StepsAside::Viewer& viewer,
                        double citySeconds,
                        const Traffic::Traffic* traffic,
                        const Movement::Car* playerCar)
{
    if (!city)
        return;

    auto& sidewalks = city->getSidewalks();
    auto& world = city->getWorld();
    people.clear();

    auto inTheWay = std::optional<Pedestrians::CarInTheWay> {};

    if (playerCar != nullptr)
        inTheWay.emplace(playerCarOf(*playerCar, world.getTerrain()), world);

    auto* car = inTheWay ? &*inTheWay : nullptr;

    if (crossingWalkers)
    {
        crossingWalkers->update(viewer.position, citySeconds, traffic, car);
        people.addFrom(crossingWalkers->getAppearances());
    }

    auto* atCrossings = crossingWalkers ? &*crossingWalkers : nullptr;
    stepsAside->update(viewer, citySeconds, atCrossings, car);

    for (auto& walker:
         stepsAside->walkersNear(viewer.position, Render::personFadeEnd))
        people.add(
            sidewalks.appearanceOf(walker, world.floorHeight(walker.pose.position)));

    touchedPeople.update(people, car, citySeconds);

    auto player = viewer.isOnFoot ? std::optional {viewer.position} : std::nullopt;
    pushedPeople->update(people, player, citySeconds, atCrossings, car);
}

eacp::Vector<Traffic::CrossingInUse> CityPeople::getCrossingsInUse() const
{
    if (!crossingWalkers)
        return {};

    return crossingWalkers->getCrossingsInUse();
}
