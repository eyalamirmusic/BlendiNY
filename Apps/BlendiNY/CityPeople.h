#pragma once

#include "LoadedCity.h"

#include <blendiny/Pedestrians/CrossingWalkers.h>
#include <blendiny/Pedestrians/PedestrianAppearance.h>
#include <blendiny/Pedestrians/PushedPeople.h>
#include <blendiny/Pedestrians/StepsAside.h>
#include <blendiny/Pedestrians/TouchedPeople.h>

#include <memory>
#include <optional>

// The people on the sidewalks and the crosswalks around the viewer. The way of those
// on the sidewalks depends on nothing but the city's clock, and they step off it round
// each other, round those who come to a crosswalk and round a viewer on foot. Main
// thread only.
class CityPeople
{
public:
    // There are no people until the first update() after this.
    void start(std::shared_ptr<const LoadedCity> cityToUse);

    // From LoadedCity::findCrossings(), for the same city. Until this is called nobody
    // crosses a street. Call it after start().
    void setCrossings(
        std::shared_ptr<const blendiny::Pedestrians::Crossings> newCrossings);

    // Call once per frame, after the traffic's update. The viewer may jump, and so may
    // the clock. Nobody steps in front of the traffic. Null when there is none. People
    // walk round the player's car or wait for it, parked or not.
    void update(const blendiny::Pedestrians::StepsAside::Viewer& viewer,
                double citySeconds,
                const blendiny::Traffic::Traffic* traffic = nullptr,
                const blendiny::Movement::Car* playerCar = nullptr);

    // For CityTraffic::setCrossingsInUse(), after each update().
    eacp::Vector<blendiny::Traffic::CrossingInUse> getCrossingsInUse() const;

    // Everyone who is close enough to be drawn, for PeopleRenderer::setPeople().
    // Valid until the next update().
    const eacp::Vector<blendiny::Pedestrians::PedestrianAppearance>&
        getPeople() const
    {
        return people;
    }

    // For the player on foot to bump into. Null before start().
    blendiny::Movement::Crowd* getCrowd()
    {
        return pushedPeople ? &*pushedPeople : nullptr;
    }

private:
    std::shared_ptr<const LoadedCity> city;
    std::shared_ptr<const blendiny::Pedestrians::Crossings> crossings;

    // All refer to the ones above.
    std::optional<blendiny::Pedestrians::StepsAside> stepsAside;
    std::optional<blendiny::Pedestrians::CrossingWalkers> crossingWalkers;
    std::optional<blendiny::Pedestrians::PushedPeople> pushedPeople;

    blendiny::Pedestrians::TouchedPeople touchedPeople;
    eacp::Vector<blendiny::Pedestrians::PedestrianAppearance> people;
};
