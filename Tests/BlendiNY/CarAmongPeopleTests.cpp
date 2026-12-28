#include "Common.h"

#include "../Pedestrians/Common.h"

#include <CityPeople.h>

#include <blendiny/Movement/PlanAxes.h>

#include <eacp/Core/Threads/ThreadPool.h>
#include <eacp/Core/Utils/Logging.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <optional>

using namespace nano;

namespace CarAmongPeopleTests
{
using namespace blendiny;
using Appearance = Pedestrians::PedestrianAppearance;
using eacp::LOG;
using Movement::Car;
using World::PointXZ;

constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
constexpr auto soho = PointXZ {-0.15f, -73.2f};

constexpr auto frameSeconds = 1.0 / 30.0;
constexpr auto pi = std::numbers::pi;

// Faster than anyone walks, catches up or steps aside.
constexpr auto fastestMove = 2.6;

double metresApart(PointXZ a, PointXZ b)
{
    return std::hypot((double) a.x - b.x, (double) a.z - b.z);
}

const Movement::CollisionWorld& world()
{
    return city()->getWorld();
}

const std::shared_ptr<const Pedestrians::Crossings>& cityCrossings()
{
    static const auto shared = city()->findCrossings();
    return shared;
}

bool isAtSeam(PointXZ place)
{
    constexpr auto widthThatShows = 0.02;
    constexpr auto furthestOffLine = 4.0;

    static const auto seams = []
    {
        auto found = eacp::Vector<PedestriansTests::Seam> {};

        for (auto& route: city()->getSidewalks().getRoutes())
            found.addFrom(PedestriansTests::seamsWiderThan(route, widthThatShows));

        return found;
    }();

    return std::ranges::any_of(
        seams,
        [&](auto& seam)
        { return metresApart(seam.position, place) < furthestOffLine; });
}

// Its front points along the heading, turned to the left by `turn`.
Car carAt(PointXZ place, double heading, double turn, double speed = 0.0)
{
    auto direction = heading + turn;
    return {.x = place.x, .z = place.z, .yaw = pi - direction, .speed = speed};
}

bool isOnRoad(const Car& car)
{
    constexpr auto halfLength = 2.465;
    constexpr auto halfWidth = 1.0;
    auto axes = Movement::PlanAxes {car.yaw};

    for (auto along: {-1.0, -0.5, 0.0, 0.5, 1.0})
        for (auto across: {-1.0, 0.0, 1.0})
        {
            auto a = along * halfLength;
            auto b = across * halfWidth;
            auto point =
                PointXZ {(float) (car.x + axes.forward.x * a + axes.right.x * b),
                         (float) (car.z + axes.forward.z * a + axes.right.z * b)};

            if (!world().isRoad(point))
                return false;
        }

    return true;
}

// How deep a body is in the car, or nothing.
double overlapOf(const Car& car, PointXZ place)
{
    constexpr auto bodyRadius = 0.2;
    constexpr auto halfLength = 2.465;
    constexpr auto halfWidth = 1.0;

    auto axes = Movement::PlanAxes {car.yaw};
    auto offset = Movement::PlanVector {place.x - car.x, place.z - car.z};
    auto depth = std::min(halfLength + bodyRadius - std::abs(axes.alongOf(offset)),
                          halfWidth + bodyRadius - std::abs(axes.acrossOf(offset)));
    return std::max(0.0, depth);
}

struct Tally
{
    void log(const char* name) const
    {
        LOG(name,
            ": moved ",
            numMoved,
            ", standing ",
            numStanding,
            ", faded ",
            numFaded,
            ", in buildings ",
            numInBuildings,
            ", on the road ",
            numOnRoad,
            ", fastest ",
            fastest,
            " m/s, jumps where the lines jump ",
            numAtSeams,
            ", longest overlap ",
            longestOverlap,
            " s, still away ",
            numDifferent);
    }

    // In the last frame.
    int numDifferent = 0;

    // In all frames.
    int numEverDifferent = 0;

    int numMoved = 0;
    int numStanding = 0;
    int numFaded = 0;
    int numInBuildings = 0;
    int numOnRoad = 0;
    int numAtSeams = 0;
    double fastest = 0.0;
    double longestOverlap = 0.0;
};

// What `watch` returns for each case, in their order. It runs on several threads, so
// it must leave the checks to the caller.
template <typename Case, typename Watch>
auto watchAll(const eacp::Vector<Case>& cases, const Watch& watch)
{
    using Result = decltype(watch(cases[0]));

    auto results = eacp::Vector<Result> {};
    results.resize(cases.size());

    auto pool = eacp::Threads::ThreadPool {{.threadCount = 6}};

    for (auto index = 0; index < cases.size(); ++index)
        pool.submit([&, index] { results[index] = watch(cases[index]); });

    pool.waitUntilIdle();
    return results;
}

// People with the car and the same people without it.
struct CarWatch : Tally
{
    explicit CarWatch(PointXZ viewerToUse, bool hasCrossings = false)
        : viewer(viewerToUse)
    {
        for (auto* each: {&people, &unaware})
        {
            each->start(city());

            if (hasCrossings)
                each->setCrossings(cityCrossings());
        }

        step(nullptr);
    }

    void step(const Car* car, double secondsOfStep = frameSeconds)
    {
        auto before = std::exchange(shown, {});
        seconds += secondsOfStep;
        people.update({viewer}, seconds, nullptr, car);
        unaware.update({viewer}, seconds);
        auto places = std::map<std::uint32_t, PointXZ> {};
        numDifferent = 0;

        for (auto& person: unaware.getPeople())
            places[person.id] = person.position;

        for (auto& person: people.getPeople())
        {
            shown[person.id] = person;
            auto known = before.find(person.id);
            auto place = places.find(person.id);
            auto isMoved = place == places.end() || place->second != person.position;
            numDifferent += isMoved;

            if (known != before.end())
                noteSpeed(metresApart(known->second.position, person.position)
                              / secondsOfStep,
                          person.position);

            if (isMoved)
                note(person);

            if (car != nullptr)
                noteOverlap(person, *car);
        }

        numEverDifferent += numDifferent;
    }

    // Leaves out the places where the city's own lines jump.
    void noteSpeed(double speed, PointXZ place)
    {
        if (speed > fastestMove && isAtSeam(place))
            ++numAtSeams;
        else
            fastest = std::max(fastest, speed);
    }

    void note(const Appearance& person)
    {
        ++numMoved;
        numStanding += person.isWaiting;
        numInBuildings += world().isInsideBuilding(person.position);
        numOnRoad += world().isRoad(person.position);
    }

    void noteOverlap(const Appearance& person, const Car& car)
    {
        constexpr auto visible = 0.24f;
        auto& time = overlapSeconds[person.id];

        if (person.opacity < visible || overlapOf(car, person.position) == 0.0)
            time = 0.0;
        else
            time += frameSeconds;

        longestOverlap = std::max(longestOverlap, time);
        numFaded += person.opacity < 1.f;
    }

    void run(double secondsToRun, const Car* car)
    {
        for (auto left = std::lround(secondsToRun / frameSeconds); left > 0; --left)
            step(car);
    }

    // In longer steps, because it takes everyone minutes.
    void letThemCatchUp(double secondsToRun)
    {
        constexpr auto secondsOfStep = 0.1;

        for (auto left = std::lround(secondsToRun / secondsOfStep); left > 0; --left)
            step(nullptr, secondsOfStep);
    }

    PointXZ viewer;
    CityPeople people;
    CityPeople unaware;
    double seconds = 0.0;
    std::map<std::uint32_t, Appearance> shown;
    std::map<std::uint32_t, double> overlapSeconds;
};

// Of somebody who passes there within the first minute.
Pedestrians::WalkerPose wayNear(PointXZ place, int number)
{
    constexpr auto secondsOfPassing = 40.0;
    auto walkers = city()->getSidewalks().walkersNear(place, 30.0, secondsOfPassing);
    return walkers[number * 7 % walkers.size()].pose;
}

struct Stand
{
    const char* name = "";
    PointXZ place;
};

constexpr auto stands = std::to_array<Stand>(
    {{"Midtown", midtown}, {"Times Square", timesSquare}, {"SoHo", soho}});

auto tParked = test("CarAmongPeople/nobodyWalksThroughACarOnTheSidewalk") = []
{
    constexpr auto placesEach = 2;
    static constexpr auto secondsParked = 40.0;

    // They catch up at 1.18 times their pace.
    static constexpr auto secondsToCatchUp = 250.0;

    struct Parked
    {
        const char* name = "";
        PointXZ place;
        Car car;
    };

    struct Tallies
    {
        Tally parked;
        Tally left;
    };

    auto cases = eacp::Vector<Parked> {};

    for (auto& stand: stands)
        for (auto number = 0; number < placesEach; ++number)
            for (auto turn: {0.0, 0.7, pi / 2.0})
            {
                auto way = wayNear(stand.place, number);
                auto car = carAt(way.position, way.heading, turn);

                if (!isOnRoad(car))
                    cases.add({stand.name, way.position, car});
            }

    auto results = watchAll(cases,
                            [&](const Parked& each)
                            {
                                auto watch = CarWatch {each.place};
                                watch.run(5.0, nullptr);
                                watch.fastest = 0.0;
                                watch.run(secondsParked, &each.car);
                                auto parked = Tally {watch};

                                watch.run(20.0, nullptr);
                                watch.letThemCatchUp(secondsToCatchUp);
                                return Tallies {parked, watch};
                            });

    auto numStanding = 0;
    auto numMoved = 0;

    for (auto index = 0; index < cases.size(); ++index)
    {
        auto& [parked, left] = results[index];
        parked.log(cases[index].name);

        // Whoever is under it when it appears.
        check(parked.longestOverlap < 0.25);
        check(parked.fastest < fastestMove);
        check(parked.numInBuildings == 0);
        check(parked.numOnRoad == 0);
        numStanding += parked.numStanding;
        numMoved += parked.numMoved;

        left.log("  after it left");
        check(left.fastest < fastestMove);
        check(left.numDifferent == 0);
        check(left.numInBuildings == 0);
        check(left.numOnRoad == 0);
    }

    check(numStanding > 100);
    check(numMoved > 1000);
};

auto tSlow = test("CarAmongPeople/aSlowCarOnTheSidewalkDrivesThroughNobody") = []
{
    struct Drive
    {
        Stand stand;
        double velocity = 0.0;
    };

    auto cases = eacp::Vector<Drive> {};

    for (auto& stand: stands)
        for (auto speed: {0.5, 1.5, 4.0})
            for (auto velocity: {speed, -speed})
                cases.add({stand, velocity});

    auto results =
        watchAll(cases,
                 [](const Drive& drive)
                 {
                     auto way = wayNear(drive.stand.place, 1);
                     auto velocity = drive.velocity;
                     auto car = carAt(way.position, way.heading, 0.0, velocity);
                     auto axes = Movement::PlanAxes {car.yaw};
                     auto watch = CarWatch {way.position};
                     auto metresDriven = 0.0;
                     watch.run(5.0, nullptr);
                     watch.fastest = 0.0;

                     while (metresDriven < 40.0)
                     {
                         car.x += axes.forward.x * velocity * frameSeconds;
                         car.z += axes.forward.z * velocity * frameSeconds;
                         metresDriven += std::abs(velocity) * frameSeconds;
                         watch.step(&car);
                     }

                     return Tally {watch};
                 });

    for (auto index = 0; index < cases.size(); ++index)
    {
        auto& tally = results[index];
        LOG(cases[index].velocity, " m/s");
        tally.log(cases[index].stand.name);
        check(tally.longestOverlap < 0.25);
        check(tally.fastest < fastestMove);
        check(tally.numInBuildings == 0);
        check(tally.numOnRoad == 0);
    }
};

auto tRoad = test("CarAmongPeople/aCarOnTheRoadChangesNothing") = []
{
    constexpr auto placesPerCheck = 5;
    constexpr auto numFrames = 600;
    auto numPlaces = 0;

    struct OnRoad
    {
        PointXZ viewer;
        Car car;
    };

    auto cases = eacp::Vector<OnRoad> {};

    for (auto& stand: stands)
        for (auto x = -30; x <= 30; x += 6)
            for (auto z = -30; z <= 30; z += 6)
            {
                auto place = PointXZ {stand.place.x + x, stand.place.z + z};
                auto car = carAt(place, x * 0.1, z * 0.1);

                if (!isOnRoad(car) || numPlaces++ % placesPerCheck != 0)
                    continue;

                auto isMoving = numPlaces % 2 == 0;
                car.speed = isMoving ? 8.0 : 0.0;
                cases.add({stand.place, car});
            }

    auto results = watchAll(cases,
                            [&](const OnRoad& each)
                            {
                                auto watch = CarWatch {each.viewer};

                                for (auto frame = 0; frame < numFrames; ++frame)
                                    watch.step(&each.car);

                                return Tally {watch};
                            });

    for (auto index = 0; index < cases.size(); ++index)
    {
        check(results[index].numEverDifferent == 0);
        check(cases[index].car.speed > 0.0 || results[index].numFaded == 0);
    }

    LOG(numPlaces, " places on the road");
    check(numPlaces > 20);
};

auto tCrossing = test("CarAmongPeople/peopleWaitForACarOnTheirCrossing") = []
{
    constexpr auto mostWatched = 12;

    struct Wait
    {
        const char* name = "";
        PointXZ place;
        Car car;
        double start = 0.0;
    };

    struct Tallies
    {
        Tally blocked;
        Tally left;
    };

    auto cases = eacp::Vector<Wait> {};

    for (auto& stand: stands)
        for (auto index: cityCrossings()->crossingsNear(stand.place, 60.0))
        {
            if (cases.size() == mostWatched)
                break;

            auto& crossing = (*cityCrossings())[index];

            if (crossing.paths.empty())
                continue;

            auto middle = (crossing.roadStart + crossing.roadEnd) / 2.0;
            auto along = crossing.along;
            auto place = PointXZ {(float) (crossing.centre.x + along.x * middle),
                                  (float) (crossing.centre.z + along.z * middle)};
            auto car = carAt(place, std::atan2(along.x, along.z), pi / 2.0);

            // Around the time when they set off, so that some are on the road.
            for (auto start: {20.0, 64.0})
                cases.add({stand.name, place, car, start});
        }

    auto results = watchAll(cases,
                            [](const Wait& each)
                            {
                                auto watch = CarWatch {each.place, true};
                                watch.run(each.start, nullptr);
                                watch.fastest = 0.0;
                                watch.longestOverlap = 0.0;
                                watch.run(60.0, &each.car);
                                auto blocked = Tally {watch};

                                watch.run(60.0, nullptr);
                                return Tallies {blocked, watch};
                            });

    auto numWithWaiting = 0;

    for (auto index = 0; index < cases.size(); ++index)
    {
        auto& [blocked, left] = results[index];
        blocked.log(cases[index].name);
        check(blocked.longestOverlap < 0.25);
        check(blocked.fastest < fastestMove);
        check(left.fastest < fastestMove);
        numWithWaiting += blocked.numMoved > 0;
    }

    LOG(numWithWaiting, " of ", cases.size(), " cars were waited for");
    check(numWithWaiting > 0);
};
} // namespace CarAmongPeopleTests
