#include "CrossingWalkersCommon.h"

#include <blendiny/Pedestrians/PersonPose.h>

#include <map>

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::Traffic::signalCycleSeconds;
using blendiny::World::PointXZ;

namespace CrossingWalkersTests
{
constexpr auto midtown = PointXZ {-700.f, -3900.f};
constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
constexpr auto greeneAndSpring = PointXZ {0.f, -154.f};
constexpr auto places = std::array {midtown, timesSquare, greeneAndSpring};

bool isSame(const PedestrianAppearance& a, const PedestrianAppearance& b)
{
    return a.id == b.id && a.position == b.position && a.height == b.height
           && a.heading == b.heading && a.gait == b.gait && a.opacity == b.opacity
           && a.strideWeight == b.strideWeight;
}

void checkManners(const CrossingWatch& watch)
{
    LOG(watch.numSetOff,
        " set off, ",
        watch.numSetOffLate,
        " of them late, ",
        watch.numCaughtOnRoad,
        " steps on the road after the yellow, the last left it after ",
        watch.latestOnRoad,
        " s, nearest in a lane ",
        watch.nearestInLane,
        " m, at most ",
        watch.most,
        " people");

    check(watch.numSetOff > 0);
    check(watch.numSetOffLate == 0);
    check(watch.numCaughtOnRoad == 0);
    check(watch.numAppearedOnRoad == 0);
    check(watch.numBackwards == 0);
    check(watch.nearestInLane >= 0.5);
    check(watch.most <= CrossingWalkers::mostWalkersWhenBusy);
    check(watch.largestStep <= 1.67 * CrossingWatch::stepSeconds);
    check(watch.largestTurn <= 0.14);
}

auto tManners = test("CrossingWalkers/keepToTheirSignalAndTheirPlaceInTheQueue") = []
{
    for (auto place: places)
    {
        auto watch = CrossingWatch {};
        watch.run(place, 3.0 * signalCycleSeconds);
        checkManners(watch);
        check(watch.numSetOff > 20);
    }
};

auto tJumps = test("CrossingWalkers/behaveAllOverTheCity") = []
{
    constexpr auto numPlaces = 24;
    auto& all = cityCrossings().getCrossings();
    auto watch = CrossingWatch {};

    for (auto index = 0; index < numPlaces; ++index)
        watch.run(all[all.size() / numPlaces * index].centre.rounded(),
                  signalCycleSeconds);

    checkManners(watch);
};

auto tQueue = test("CrossingWalkers/standBehindTheKerbAndFaceTheRoad") = []
{
    auto watch = CrossingWatch {};
    auto numStanding = 0;
    auto longestQueue = 0;

    for (auto second = 0; second < (int) signalCycleSeconds; ++second)
    {
        watch.run(midtown, 1.0);

        forEveryCrossingWalker(watch.people,
                               [&](const WalkerAtCrossing& each)
                               {
                                   auto& now = each.walker.now;

                                   if (now.speed > 0.0 || now.strideWeight > 0.0
                                       || now.distance < each.path.waitingPoint)
                                       return;

                                   auto& direction = each.path.direction;
                                   auto heading =
                                       std::atan2(direction.x, direction.z);
                                   ++numStanding;
                                   check(now.distance == each.path.waitingPoint);
                                   check(angleBetween(now.heading, heading) < 0.01);

                                   auto numBehind = (int) std::ranges::count_if(
                                       each.lane.walkers,
                                       [&](const CrossingWalker& other)
                                       { return other.now.speed == 0.0; });
                                   longestQueue = std::max(longestQueue, numBehind);
                               });
    }

    check(numStanding > 20);
    check(longestQueue >= 2);
};

auto tRepeat = test("CrossingWalkers/areTheSameForTheSameClockAndPath") = []
{
    auto first = CrossingWatch {};
    auto second = CrossingWatch {};
    auto numCompared = 0;

    for (auto step = 0; step < 1800; ++step)
    {
        auto viewer = PointXZ {midtown.x + (float) step * 0.05f, midtown.z};
        first.step(viewer);
        second.step(viewer);

        check(std::ranges::equal(
            first.people.getAppearances(), second.people.getAppearances(), isSame));
        numCompared += first.people.getAppearances().size();
    }

    check(numCompared > 1000);
};

auto tFrameRate = test("CrossingWalkers/doNotDependOnTheFrameRate") = []
{
    constexpr auto seconds = 60;
    constexpr auto offset = 0.01;
    auto slow = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};
    auto fast = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};

    for (auto frame = 0; frame <= seconds * 20; ++frame)
        slow.update(midtown, frame / 20.0 + offset);

    for (auto frame = 0; frame <= seconds * 144; ++frame)
        fast.update(midtown, frame / 144.0 + offset);

    check(!slow.getAppearances().empty());
    check(std::ranges::equal(slow.getAppearances(), fast.getAppearances(), isSame));
};

auto tJumpingClock = test("CrossingWalkers/followAClockThatJumps") = []
{
    auto people = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};
    auto other = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};
    people.update(midtown, 5000.0);
    people.update(timesSquare, 10.0);
    other.update(timesSquare, 10.0);

    check(!people.getAppearances().empty());
    check(
        std::ranges::equal(people.getAppearances(), other.getAppearances(), isSame));
};

// Between two frames nobody jumps, appears or vanishes at once.
auto tSmooth = test("CrossingWalkers/moveAndFadeSmoothlyAroundAMovingViewer") = []
{
    constexpr auto frameSeconds = 1.0 / 60.0;
    constexpr auto mostFade = 0.04f;
    auto people = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};
    auto before = eacp::Vector<PedestrianAppearance> {};
    auto largestMove = 0.0;
    auto largestDrop = 0.f;
    auto largestFade = 0.f;
    auto largestWeight = 0.f;

    for (auto frame = 0; frame < 60 * 150; ++frame)
    {
        auto viewer = PointXZ {midtown.x + (float) frame * 0.025f, midtown.z};
        people.update(viewer, 200.0 + frame * frameSeconds);

        if (frame > 0)
        {
            for (auto& person: people.getAppearances())
            {
                auto old =
                    std::ranges::find(before, person.id, &PedestrianAppearance::id);

                if (old == before.end())
                {
                    largestFade = std::max(largestFade, person.opacity);
                    continue;
                }

                largestMove = std::max(
                    largestMove, distanceBetween(old->position, person.position));
                largestDrop =
                    std::max(largestDrop, std::abs(person.height - old->height));
                largestFade =
                    std::max(largestFade, std::abs(person.opacity - old->opacity));
                largestWeight =
                    std::max(largestWeight,
                             std::abs(person.strideWeight - old->strideWeight));
            }

            for (auto& person: before)
                if (std::ranges::count(people.getAppearances(),
                                       person.id,
                                       &PedestrianAppearance::id)
                    == 0)
                    largestFade = std::max(largestFade, person.opacity);
        }

        before = people.getAppearances();
    }

    LOG("moves of ",
        largestMove,
        " m, drops of ",
        largestDrop,
        " m, fades of ",
        largestFade,
        ", strides that change by ",
        largestWeight);
    check(largestMove < 0.03);
    check(largestDrop < 0.02f);
    check(largestFade < mostFade);
    check(largestWeight < 0.07f);
};

auto tGround = test("CrossingWalkers/standOnTheGround") = []
{
    constexpr auto kerbHeight = 0.146;
    auto numOffGround = 0;
    auto numPeople = 0;

    for (auto place: places)
    {
        auto people = CrossingWalkers {cityCrossings(), sohoWorld().getTerrain()};

        for (auto second = 0; second < (int) signalCycleSeconds; ++second)
        {
            people.update(place, second);

            for (auto& person: people.getAppearances())
            {
                auto off = std::abs(sohoWorld().floorHeight(person.position)
                                    - person.height);
                ++numPeople;
                numOffGround += off > 0.01;
                check(off < kerbHeight);
            }
        }
    }

    // Those that step down from the kerb or up to it.
    LOG(numOffGround, " of ", numPeople, " are at a kerb");
    check(numOffGround < numPeople * 0.04);
};

auto tPassing = test("CrossingWalkers/areWalkedRoundOnTheSidewalk") = []
{
    for (auto place: places)
    {
        auto meetings = watchMeetings(place, 2.0 * signalCycleSeconds);
        LOG(meetings.numTouching,
            " times somebody touches a person at a crossing, ",
            meetings.numTouchingOnLines,
            " times if nobody makes way, ",
            meetings.numTouchingWaiting,
            " and ",
            meetings.numTouchingWaitingOnLines,
            " of them at the kerb");

        check(meetings.numOffSidewalk == 0);
        check(meetings.numTouchingOnLines > 0);
        check(meetings.numTouching < meetings.numTouchingOnLines / 2);
    }
};

auto tForecast = test("CrossingWalkers/areExpectedWhereTheyGo") = []
{
    constexpr auto seconds = 0.5;
    auto watch = CrossingWatch {};
    watch.run(midtown, 20.0);

    for (auto round = 0; round < 60; ++round)
    {
        auto expected = std::map<std::uint32_t, PointXZ> {};
        watch.people.forEachWalker(
            [&](const CrossingWalker& walker, const CrossingPath& path)
            {
                auto pose = poseOnPath(walker, path, seconds);
                expected[walker.id] = pose.position;

                if (walker.isHeldAtKerb)
                    check(poseOnPath(walker, path, 100.0).distance
                          <= path.waitingPoint);
            });

        watch.run(midtown, seconds);
        watch.people.forEachWalker(
            [&](const CrossingWalker& walker, const CrossingPath&)
            {
                if (expected.contains(walker.id))
                    check(distanceBetween(expected[walker.id],
                                          walker.now.position.rounded())
                          < 0.7);
            });
    }
};

auto tStride = test("CrossingWalkers/closeTheirFeetAsTheyStop") = []
{
    auto person = PedestrianAppearance {.gait = 0.2f};
    auto footOf = [&](float strideWeight)
    {
        person.strideWeight = strideWeight;
        return WalkState::of(person).strideWeight;
    };

    check(footOf(1.f) == 1.f);
    check(footOf(0.4f) == 0.4f);
    person.isWaiting = true;
    check(footOf(0.4f) == 0.f);
};
} // namespace CrossingWalkersTests
