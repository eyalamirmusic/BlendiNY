#include "Common.h"

#include <CityPeople.h>

#include <blendiny/World/Surface.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>

using namespace nano;

namespace CityPeopleTests
{
using namespace blendiny;

struct Place
{
    World::PointXZ point;

    // Counted in the city's data when the clock is 0.
    int within67 = 0;
    int within123 = 0;
};

constexpr auto midtown = Place {{-700.f, -3900.f}, 52, 137};
constexpr auto timesSquare = Place {{-983.f, -3974.f}, 120, 262};
constexpr auto harlem = Place {{-1400.f, -10400.f}, 29, 89};
constexpr auto downtown = Place {{200.f, 1900.f}, 48, 118};
constexpr auto soho = Place {{-0.15f, -73.2f}};

CityPeople peopleAt(const Place& place, double seconds)
{
    auto people = CityPeople {};
    people.start(city());
    people.update({place.point}, seconds);
    return people;
}

int countWithin(const CityPeople& people, World::PointXZ centre, float radius)
{
    auto isNear = [&](const Pedestrians::PedestrianAppearance& person)
    {
        return std::hypot(person.position.x - centre.x, person.position.z - centre.z)
               <= radius;
    };

    return (int) std::ranges::count_if(people.getPeople(), isNear);
}

bool isWithinFivePercent(int count, int expected)
{
    return std::abs(count - expected) <= 0.05 * expected;
}

auto tPeopleOff = test("CityPeople/areNoneUntilStarted") = []
{
    auto people = CityPeople {};
    people.update({}, 1.0);

    check(people.getPeople().empty());
};

auto tPeopleCounts = test("CityPeople/areAsManyAsInTheCitysData") = []
{
    for (auto& place: {midtown, timesSquare, harlem, downtown})
    {
        auto people = peopleAt(place, 0.0);

        check(isWithinFivePercent(countWithin(people, place.point, 67.f),
                                  place.within67));
        check(isWithinFivePercent(people.getPeople().size(), place.within123));
    }
};

auto tPeopleSoho = test("CityPeople/areAtTheStartInSohoToo") = []
{ check(countWithin(peopleAt(soho, 0.0), soho.point, 67.f) > 10); };

// The city's data leads a few routes elsewhere through the corner of a building.
auto tPeopleOutside = test("CityPeople/walkOutsideTheBuildings") = []
{
    for (auto& place: {midtown, harlem, soho})
    {
        for (auto seconds: {0.0, 60.0, 3600.0})
        {
            auto people = peopleAt(place, seconds);

            for (auto& person: people.getPeople())
                check(!city()->getWorld().isInsideBuilding(person.position));
        }
    }
};

auto tPeopleGround = test("CityPeople/standOnTheGround") = []
{
    auto& world = city()->getWorld();

    for (auto& place: {midtown, timesSquare, harlem, downtown, soho})
    {
        for (auto seconds: {0.0, 60.0, 3600.0})
        {
            auto people = peopleAt(place, seconds);

            for (auto& person: people.getPeople())
            {
                check(world.getGround().levelAt(person.position).has_value());
                check(person.height == world.floorHeight(person.position));
            }
        }
    }
};

auto tPeopleCross = test("CityPeople/crossTheStreetsToo") = []
{
    constexpr auto secondsOfWalkSignal = 15.0;
    auto people = peopleAt(midtown, secondsOfWalkSignal);
    auto numOnRoad = [&]
    {
        return std::ranges::count_if(
            people.getPeople(),
            [](const Pedestrians::PedestrianAppearance& person)
            {
                auto ground =
                    city()->getWorld().getGround().levelAt(person.position);
                return ground && ground->surface == (int) World::Surface::Asphalt;
            });
    };

    auto before = people.getPeople().size();
    auto onRoadBefore = numOnRoad();
    check(people.getCrossingsInUse().empty());
    people.setCrossings(city()->findCrossings());
    people.update({midtown.point}, secondsOfWalkSignal);
    check(!people.getCrossingsInUse().empty());

    check(people.getPeople().size() > before);
    check(numOnRoad() > onRoadBefore);
};

auto tPeopleRepeat = test("CityPeople/dependOnNothingButTheClock") = []
{
    auto direct = peopleAt(midtown, 60.0);
    auto wandering = peopleAt(harlem, 10.0);
    wandering.update({midtown.point}, 60.0);

    auto isSame = [](const Pedestrians::PedestrianAppearance& a,
                     const Pedestrians::PedestrianAppearance& b)
    {
        return a.id == b.id && a.position.x == b.position.x
               && a.position.z == b.position.z && a.height == b.height
               && a.heading == b.heading && a.gait == b.gait;
    };

    check(std::ranges::equal(direct.getPeople(), wandering.getPeople(), isSame));
};
} // namespace CityPeopleTests
