#include <CityPeople.h>

#include <blendiny/Movement/Walker.h>
#include <blendiny/Render/PersonInstance.h>

#include <eacp/Core/Utils/Logging.h>
#include <eacp/Core/Utils/Time.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

using namespace blendiny;
using eacp::LOG;
using eacp::Time::Samples;
using eacp::Time::Stopwatch;
using World::PointXZ;

namespace
{
constexpr auto framesPerSecond = 60.0;
constexpr auto numFrames = 3600;

double metresBetween(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

template <typename Frame>
Samples measured(Frame&& frame)
{
    auto samples = Samples {};
    auto total = Stopwatch {};

    for (auto index = 0; index < numFrames; ++index)
    {
        auto stopwatch = Stopwatch {};
        frame(index / framesPerSecond);
        samples.add(stopwatch.elapsedMilliseconds());
    }

    LOG("  ", total.elapsedMilliseconds() * 1000.0 / numFrames, " us on average");
    return samples;
}

void reportTime(const char* name,
                const std::shared_ptr<const LoadedCity>& city,
                const std::shared_ptr<const Pedestrians::Crossings>& crossings,
                PointXZ place)
{
    auto& sidewalks = city->getSidewalks();
    auto drawn = eacp::Vector<Pedestrians::PedestrianAppearance> {};

    auto onLines = [&](double seconds)
    {
        drawn.clear();

        for (auto& walker:
             sidewalks.walkersNear(place, Render::personFadeEnd, seconds))
            drawn.add(sidewalks.appearanceOf(
                walker, city->getWorld().floorHeight(walker.pose.position)));
    };

    LOG(name, ", in each frame:");
    LOG("  on their lines: ", measured(onLines).describe());

    for (auto withCrossings: {false, true})
    {
        auto people = CityPeople {};
        auto update = [&](double seconds) { people.update({place, true}, seconds); };
        people.start(city);

        if (withCrossings)
            people.setCrossings(crossings);

        auto first = Stopwatch {};
        update(0.0);
        auto firstMilliseconds = first.elapsedMilliseconds();

        LOG(withCrossings ? "  and crossing: " : "  stepping aside: ",
            measured(update).describe());
        LOG("  the first frame: ",
            firstMilliseconds,
            " ms, ",
            people.getPeople().size(),
            " people after the last");
    }

    auto people = CityPeople {};
    people.start(city);
    people.setCrossings(crossings);
    auto walker = Movement::Walker {city->getWorld(), {place.x, place.z}};

    auto runIntoThem = [&](double seconds)
    {
        auto position = walker.getPosition().rounded();
        people.update({position, true}, seconds);

        // The nearest person's way.
        auto metresTo = [&](auto& person)
        { return metresBetween(person.position, position); };
        auto nearest = std::ranges::min_element(people.getPeople(), {}, metresTo);

        if (nearest != people.getPeople().end())
            walker.update(city->getWorld(),
                          {.forward = 1.0,
                           .run = 1.0,
                           .yaw = std::atan2(nearest->position.x - position.x,
                                             position.z - nearest->position.z)},
                          1.0 / framesPerSecond,
                          people.getCrowd());
    };

    LOG("  while the player runs into them: ", measured(runIntoThem).describe());

    // Across the nearest person's way.
    auto nearby = sidewalks.walkersNear(place, 44.0, 10.0);

    if (nearby.empty())
        return;

    auto& pose = nearby.front().pose;
    auto car = Movement::Car {.x = pose.position.x,
                              .z = pose.position.z,
                              .yaw = std::numbers::pi / 2.0 - pose.heading};
    people.start(city);
    people.setCrossings(crossings);

    auto waitForCar = [&](double seconds)
    { people.update({place, false}, seconds, nullptr, &car); };

    LOG("  while a car stands across a sidewalk: ", measured(waitForCar).describe());
}

struct Overlaps
{
    void count(const eacp::Vector<Pedestrians::PosedWalker>& people, PointXZ player)
    {
        constexpr auto touching = 0.5;

        for (auto a = 0; a < people.size(); ++a)
        {
            auto place = people[a].pose.position;
            ++numPeople;
            numWithPlayer += metresBetween(place, player) < touching;

            for (auto b = a + 1; b < people.size(); ++b)
                numPairs += metresBetween(place, people[b].pose.position) < touching;
        }
    }

    void log(const char* name) const
    {
        LOG("  ",
            name,
            ": ",
            numPairs,
            " pairs and ",
            numWithPlayer,
            " times the player, in ",
            numPeople,
            " looks at someone");
    }

    std::int64_t numPeople = 0;
    std::int64_t numPairs = 0;
    std::int64_t numWithPlayer = 0;
};

// In someone's way, where there is anyone.
PointXZ onALineNear(const Pedestrians::SidewalkRoutes& routes,
                    PointXZ place,
                    double radius)
{
    constexpr auto secondsOfPassing = 30.0;
    auto walkers = routes.walkersNear(place, radius, secondsOfPassing);
    auto nearest = std::ranges::min_element(
        walkers,
        {},
        [&](auto& walker) { return metresBetween(walker.pose.position, place); });
    return nearest == walkers.end() ? place : nearest->pose.position;
}

// Over a square of places around the middle one, with a player who stands still.
void reportOverlaps(const char* name,
                    const LoadedCity& city,
                    PointXZ middle,
                    bool isOnFoot)
{
    constexpr auto placesFromMiddle = 4;
    constexpr auto metresBetweenPlaces = 80.f;
    constexpr auto radius = 40.0;
    constexpr auto secondsWatched = 60.0;
    constexpr auto looksPerSecond = 10.0;

    auto& routes = city.getSidewalks();
    auto onLines = Overlaps {};
    auto aside = Overlaps {};

    for (auto x = -placesFromMiddle; x <= placesFromMiddle; ++x)
        for (auto z = -placesFromMiddle; z <= placesFromMiddle; ++z)
        {
            auto place = onALineNear(routes,
                                     {middle.x + x * metresBetweenPlaces,
                                      middle.z + z * metresBetweenPlaces},
                                     radius);
            auto stepsAside = Pedestrians::StepsAside {routes, city.getWorld()};

            for (auto look = 0; look < secondsWatched * looksPerSecond; ++look)
            {
                auto seconds = look / looksPerSecond;
                stepsAside.update({place, isOnFoot}, seconds);
                auto people = routes.walkersNear(place, radius, seconds);
                onLines.count(people, place);

                for (auto& walker: people)
                    walker = stepsAside.apply(walker);

                aside.count(people, place);
            }
        }

    LOG(name, isOnFoot ? " on foot" : " in flight", ", closer than 0.5 m:");
    onLines.log("on their lines");
    aside.log("stepping aside");
}
} // namespace

int main(int argc, char*[])
{
    auto onlyTimes = argc > 1;
    constexpr auto midtown = PointXZ {-700.f, -3900.f};
    constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
    constexpr auto soho = PointXZ {-0.15f, -73.2f};

    auto loading = Stopwatch {};
    auto city = LoadedCity::embedded();
    LOG("The city loads in ", loading.elapsedMilliseconds(), " ms");
    loading.restart();
    auto crossings = city->findCrossings();
    LOG("The crossings take another ", loading.elapsedMilliseconds(), " ms");

    reportTime("Midtown", city, crossings, midtown);
    reportTime("Times Square", city, crossings, timesSquare);
    reportTime("SoHo", city, crossings, soho);

    if (onlyTimes)
        return 0;

    for (auto isOnFoot: {false, true})
    {
        reportOverlaps("Midtown", *city, midtown, isOnFoot);
        reportOverlaps("SoHo", *city, soho, isOnFoot);
    }
}
