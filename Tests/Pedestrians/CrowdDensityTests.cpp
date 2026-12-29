#include "CrossingSoak.h"

#include <blendiny/Pedestrians/WalkerSpacing.h>

#include <eacp/Core/Utils/Logging.h>

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;

namespace CrowdDensityTests
{
using blendiny::Movement::PlanVector;
using blendiny::Traffic::signalCycleSeconds;
using blendiny::World::PointXZ;
using eacp::LOG;

constexpr auto crowded = 0.94;
constexpr auto lively = 0.73;
constexpr auto wideEnough = 2.0;

constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
constexpr auto fifthAvenue = PointXZ {-482.f, -4591.f};
constexpr auto quietMidtown = PointXZ {-700.f, -3900.f};
constexpr auto harlem = PointXZ {-1400.f, -10400.f};

double levelAt(PlanVector centre)
{
    return crossingDemandAt(centre, wideEnough).level;
}

auto tAreas = test("CrossingDemand/isHighInTheBusyAreasOnly") = []
{
    check(levelAt({-983.0, -3974.0}) == crowded);
    check(levelAt({-853.0, -3974.0}) == crowded);
    check(levelAt({-851.0, -3974.0}) == 0.0);
    check(levelAt({-983.0, -3730.0}) == crowded);
    check(levelAt({-983.0, -3728.0}) == 0.0);

    check(levelAt({-121.0, -3900.0}) == lively);
    check(levelAt({-482.0, -4591.0}) == lively);
    check(levelAt({-862.0, -3152.0}) == lively);
    check(levelAt({0.0, -1700.0}) == lively);
    check(levelAt({-1400.0, -10400.0}) == 0.0);

    check(!crossingDemandAt({-983.0, -3974.0}, 1.2).isBusy());
};

auto tFountain = test("CrossingDemand/letsFiveAtATimeCrossByTheFountain") = []
{
    auto byFountain = crossingDemandAt({-470.29, -5116.24}, wideEnough);
    check(byFountain.level == crowded);
    check(byFountain.mostPerPath == 5);

    auto southOfIt = crossingDemandAt({-469.38, -5098.24}, wideEnough);
    check(southOfIt.level == crowded);
    check(southOfIt.mostPerPath == 3);

    check(crossingDemandAt({-983.0, -3974.0}, wideEnough).mostPerPath == 3);
};

auto tSoho = test("CrossingDemand/isHighAtSohosInnerJunctions") = []
{
    for (auto street: {10.0, -154.0, -315.0})
        for (auto avenue: {-75.0, 0.0, 75.0})
            check(sohoCrossingDemandAt({avenue, street}).level == lively);

    check(!sohoCrossingDemandAt({160.0, -154.0}).isBusy());
    check(!sohoCrossingDemandAt({0.0, 150.0}).isBusy());
};

auto tCity = test("CrossingDemand/reachesTheCitysCrossings") = []
{
    auto demandOfNearest = [](PointXZ place)
    {
        return cityCrossings()[cityCrossings().crossingsNear(place, 90.0)[0]].demand;
    };

    check(demandOfNearest(timesSquare).level == crowded);
    check(demandOfNearest(fifthAvenue).level == lively);
    check(demandOfNearest({0.f, -154.f}).level == lively);
    check(demandOfNearest({0.f, -154.f}).hasSmallCorners);
    check(!demandOfNearest(quietMidtown).isBusy());
    check(!demandOfNearest(harlem).isBusy());
};

struct Intervals
{
    double shortest = std::numeric_limits<double>::infinity();
    double longest = 0.0;
    int number = 0;
};

// From somebody's arrival to the time at which the next one may come.
Intervals intervalsAt(PointXZ viewer, double wantedLevel)
{
    using LaneKey = std::pair<CrossingIndex, int>;

    auto watch = CrossingWatch {};
    auto numArrived = std::map<LaneKey, int> {};
    auto found = Intervals {};

    for (auto step = 0; step < 300.0 / CrossingWatch::stepSeconds; ++step)
    {
        watch.step(viewer);
        auto stepStart = (watch.numSteps - 1) * CrossingWatch::stepSeconds;

        for (auto& active: watch.people.getActiveCrossings())
        {
            if (cityCrossings()[active.crossing].demand.level != wantedLevel)
                continue;

            for (auto index = 0; index < active.lanes.size(); ++index)
            {
                auto& lane = active.lanes[index];
                auto known = numArrived.find({active.crossing, index});

                if (known != numArrived.end() && lane.numArrived > known->second)
                {
                    auto seconds = lane.nextArrival - stepStart;
                    found.shortest = std::min(found.shortest, seconds);
                    found.longest = std::max(found.longest, seconds);
                    ++found.number;
                }

                numArrived[{active.crossing, index}] = lane.numArrived;
            }
        }
    }

    LOG(found.number,
        " arrivals, the next one after ",
        found.shortest,
        " to ",
        found.longest,
        " s");
    return found;
}

auto tIntervals = test("CrossingWalkers/comeMoreOftenWhereItIsBusy") = []
{
    constexpr auto rounding = 1e-6;
    constexpr auto shortest = 6.823;
    constexpr auto range = 40 * 0.197;

    for (auto [place, level]:
         {std::pair {timesSquare, crowded}, std::pair {fifthAvenue, lively}})
    {
        auto first = shortest + (1.0 - level) * 11.0;
        auto busy = intervalsAt(place, level);
        check(busy.number > 20);
        check(busy.shortest >= first - rounding);
        check(busy.shortest < 14.0);
        check(busy.longest <= first + range + rounding);
    }

    for (auto place: {quietMidtown, harlem})
    {
        auto quiet = intervalsAt(place, 0.0);
        check(quiet.number > 10);
        check(quiet.shortest >= 14.0 - rounding);
        check(quiet.longest <= 30.0 + rounding);
    }
};

struct Most
{
    int inTotal = 0;
    int perPath = 0;
};

Most mostAt(PointXZ viewer)
{
    auto watch = CrossingWatch {};
    auto most = Most {};

    for (auto second = 0; second < 3 * (int) signalCycleSeconds; ++second)
    {
        watch.run(viewer, 1.0);
        most.inTotal = std::max(most.inTotal, watch.people.walkerCount());

        for (auto& active: watch.people.getActiveCrossings())
            for (auto& lane: active.lanes)
            {
                auto& demand = cityCrossings()[active.crossing].demand;
                check(lane.walkers.size() <= demand.mostPerPath);
                most.perPath = std::max(most.perPath, lane.walkers.size());
            }
    }

    LOG("At most ", most.inTotal, " people, ", most.perPath, " of them on a path");
    return most;
}

auto tLimits = test("CrossingWalkers/areMoreWhereItIsBusyWithinTheLimits") = []
{
    auto busy = mostAt(fifthAvenue);
    check(busy.inTotal > CrossingWalkers::mostWalkers);
    check(busy.inTotal <= CrossingWalkers::mostWalkersWhenBusy);
    check(busy.perPath == 3);

    for (auto place: {quietMidtown, harlem})
    {
        auto quiet = mostAt(place);
        check(quiet.inTotal <= CrossingWalkers::mostWalkers);
        check(quiet.perPath <= 3);
    }
};

auto tFollowers = test("CrossingWalkers/queueOneBehindTheOtherAtABusyKerb") = []
{
    constexpr auto nearest = 1.219;
    constexpr auto furthest = nearest + 70 * 0.014;
    constexpr auto movedInAStep = 0.06;
    auto numFollowers = 0;
    auto longestQueue = 0;

    for (auto phase = 0; phase < 8; ++phase)
    {
        auto watch = CrossingWatch {};
        watch.run(harlem, 1.0 + phase * 11.0);
        watch.step(timesSquare);

        for (auto& active: watch.people.getActiveCrossings())
        {
            check(cityCrossings()[active.crossing].demand.level == crowded);

            for (auto& lane: active.lanes)
            {
                longestQueue = std::max(longestQueue, lane.walkers.size());

                for (auto index = 1; index < lane.walkers.size(); ++index)
                {
                    auto metres = lane.walkers[index - 1].now.distance
                                  - lane.walkers[index].now.distance;
                    ++numFollowers;
                    check(metres >= nearest - movedInAStep);
                    check(metres <= furthest + movedInAStep);
                }
            }
        }
    }

    LOG(numFollowers,
        " people behind others, at most ",
        longestQueue,
        " in a queue");
    check(numFollowers > 40);
    check(longestQueue == 3);
};

// Those who come from two crossings can brush past each other at a corner.
auto tStuck = test("CrossingSoak/nobodyIsStuckOrStaysInAnotherWhereItIsBusy") = []
{
    constexpr auto touchingMetres = 0.43;
    constexpr auto longestBrush = 1.0;

    for (auto place: {timesSquare, fifthAvenue, PointXZ {0.f, -154.f}})
    {
        auto secondsTouching =
            std::map<std::pair<std::uint32_t, std::uint32_t>, double> {};
        auto longestTouch = 0.0;
        auto soak = CrossingSoak {Yielding::On};
        auto secondsStanding = std::map<std::uint32_t, double> {};
        auto longestWait = 0.0;
        auto steps = (int) std::lround(240.0 / CrossingSoak::stepSeconds);

        for (auto step = 0; step < steps; ++step)
        {
            soak.step(place);
            auto all = eacp::Vector<const CrossingWalker*> {};

            forEveryCrossingWalker(soak.people.people,
                                   [&](const WalkerAtCrossing& each)
                                   {
                                       auto& seconds =
                                           secondsStanding[each.walker.id];
                                       seconds =
                                           each.walker.now.speed == 0.0
                                               ? seconds + CrossingSoak::stepSeconds
                                               : 0.0;
                                       longestWait = std::max(longestWait, seconds);
                                       all.add(&each.walker);
                                   });

            for (auto a = 0; a < all.size(); ++a)
                for (auto b = a + 1; b < all.size(); ++b)
                    if (metresApart(*all[a], *all[b]) < touchingMetres)
                    {
                        auto& seconds = secondsTouching[{all[a]->id, all[b]->id}];
                        seconds += CrossingSoak::stepSeconds;
                        longestTouch = std::max(longestTouch, seconds);
                    }
        }

        LOG(soak.people.numSetOff,
            " crossed, ",
            soak.meanPeople(),
            " people on average, the longest stood for ",
            longestWait,
            " s, ",
            secondsTouching.size(),
            " pairs brushed past each other, for at most ",
            longestTouch,
            " s, a car blocked a junction for ",
            soak.longestBlock,
            " s");

        check(soak.people.numSetOff > 30);
        check(soak.people.numSetOffLate == 0);
        check(soak.people.numCaughtOnRoad == 0);
        check(soak.touching.empty());
        check(longestWait < signalCycleSeconds);
        check(longestTouch < longestBrush);
        check(soak.longestBlock < signalCycleSeconds);
    }
};

auto tNamedStreets = test("WalkerSpacing/isTighterOnNamedStreets") = []
{
    // Theatres, shops and Mulberry Street.
    check(walkerSpacingOf(1054) == 4.41);
    check(walkerSpacingOf(2388) == 13.991);
    check(walkerSpacingOf(29283) == 6.531);
    check(walkerSpacingOf(10432) == 7.29);
    check(walkerSpacingOf(6746) == 8.97);

    // Upper Fifth Avenue and lower Broadway, by the route's seed.
    check(isNear(walkerSpacingOf(15688), 9.939, 1e-9));
    check(isNear(walkerSpacingOf(10886), 10.41, 1e-9));
};

auto tOrdinaryStreets = test("WalkerSpacing/goesByTheClassOfOrdinaryStreets") = []
{
    check(walkerSpacingOf(5) == 63.0);
    check(walkerSpacingOf(1) == 31.0);
    check(walkerSpacingOf(2) == 23.8);
    check(walkerSpacingOf(3) == 18.82);
    check(walkerSpacingOf(4) == 15.0);
};

auto tRoutes = test("CityRoutes/areFullerOnNamedStreets") = []
{
    for (auto id: {1054, 15688, 10886, 1, 26961})
    {
        auto& route = cityRoutes()[*cityRoutes().find(id)];
        auto wanted = std::lround(route.streamLength() / walkerSpacingOf(id));
        check(route.walkersPerStream == wanted);
        check(
            isNear(route.gap * route.walkersPerStream, route.streamLength(), 1e-9));
    }

    // Those from 1,000,000 on belong to the original's hand-placed walks.
    check(cityRoutes().getRoutes().back().id < 1000000);
};
} // namespace CrowdDensityTests
