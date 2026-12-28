#include "CrossingsCommon.h"

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::Movement::PlanVector;
using blendiny::Traffic::SignalLight;
using blendiny::Traffic::StreetAxis;
using blendiny::World::PointXZ;
using blendiny::World::Surface;

namespace CrossingsTests
{
constexpr auto liveRadius = 67.0;

constexpr auto timesSquare = PointXZ {-983.f, -3974.f};
constexpr auto westBroadwayAndSpring = PointXZ {-150.f, -154.f};
constexpr auto broadwayAndBroome = PointXZ {160.f, 10.f};

constexpr auto viewpoints = std::array {timesSquare,
                                        PointXZ {-298.f, -2391.f},
                                        PointXZ {-121.f, -3900.f},
                                        PointXZ {-862.f, -3152.f},
                                        PointXZ {0.f, -1700.f},
                                        westBroadwayAndSpring,
                                        broadwayAndBroome};

double metresBetween(PlanVector a, PlanVector b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

PlanVector pointAt(const CrossingPath& path, double distance)
{
    auto after = std::ranges::lower_bound(
        path.points, distance, {}, &CrossingPathPoint::distance);

    if (after == path.points.begin())
        return after->position;

    auto before = after - 1;
    auto part = (distance - before->distance) / (after->distance - before->distance);
    return {std::lerp(before->position.x, after->position.x, part),
            std::lerp(before->position.z, after->position.z, part)};
}

template <typename Check>
void forEveryPath(Check&& checkPath)
{
    for (auto& crossing: cityCrossings().getCrossings())
        for (auto& path: crossing.paths)
            checkPath(crossing, path);
}

const blendiny::Movement::Posts& cityTrunks()
{
    static const auto trunks = []
    {
        auto posts = eacp::Vector<blendiny::Movement::Post> {};

        for (auto& tile: tilesWithSoho())
            for (auto& tree: tile.trees)
                posts.add({.position = {tree.position.x, tree.position.z},
                           .radius = tree.trunkDiameter.value_or(0.2f) * 0.5});

        return blendiny::Movement::Posts {posts};
    }();
    return trunks;
}

auto tCandidates = test("Crossings/tenThousandCrosswalksHaveASignalAndFit") = []
{
    auto spans = crosswalkSpansOf(cityTiles(), sohoWorld().getGround());
    auto numCrosstown =
        std::ranges::count(spans, StreetAxis::Crosstown, &CrosswalkSpan::axis);

    check(spans.size() == 10147);
    check(numCrosstown == 5405);
    check(spans.size() - numCrosstown == 4742);
};

auto tCounts = test("Crossings/everyCandidateIsAccountedFor") = []
{
    auto& counts = cityCrossings().getCounts();
    auto numDirectionsWithout = 0;

    for (auto count: counts.withoutPath)
        numDirectionsWithout += count;

    auto numSearched = counts.candidates - counts.replaced - counts.notWhole;

    LOG(counts.candidates,
        " candidates, ",
        counts.notWhole,
        " not whole, ",
        counts.withOnePath,
        " with one path, ",
        counts.withTwoPaths,
        " with two");

    check(2 * numSearched
          == numDirectionsWithout + counts.withOnePath + 2 * counts.withTwoPaths);
    check(cityCrossings().getCrossings().size()
          == counts.withOnePath + counts.withTwoPaths);
};

auto tPlaces = test("Crossings/everyPathIsOnSidewalkOrRoadAndMeetsNothing") = []
{
    constexpr auto step = 0.1;
    constexpr auto kerbTolerance = 0.05;
    constexpr auto clearance = 0.2;

    // The city's data leaves it out of both the road and the sidewalk.
    constexpr auto kerbStripWidth = 0.15;

    auto numPaths = 0;
    auto numOffGround = 0;
    auto numInBuildings = 0;
    auto numInPosts = 0;
    auto numInTrunks = 0;

    forEveryPath(
        [&](const Crossing&, const CrossingPath& path)
        {
            ++numPaths;

            for (auto distance = 0.0; distance < path.length(); distance += step)
            {
                auto point = pointAt(path, distance);
                auto ground = worldWithPosts().getGround().levelAt(point.rounded());
                auto surface = ground ? ground->surface : -1;
                auto mayBeOnRoad = distance > path.nearKerb - kerbTolerance
                                   && distance < path.farKerb + kerbTolerance;
                auto isAtKerb = std::min(std::abs(distance - path.nearKerb),
                                         std::abs(distance - path.farKerb))
                                < kerbStripWidth;

                numOffGround +=
                    surface != (int) Surface::Flags
                    && !(mayBeOnRoad && surface == (int) Surface::Asphalt)
                    && !isAtKerb;
                numInBuildings +=
                    worldWithPosts().getFootprints().contains(point.rounded());
                numInPosts += worldWithPosts().getPosts().isWithin(point, clearance);
                numInTrunks += cityTrunks().isWithin(point, 0.0);
            }
        });

    LOG(numPaths,
        " paths, points off the ground: ",
        numOffGround,
        ", in buildings: ",
        numInBuildings,
        ", at posts: ",
        numInPosts,
        ", in trunks: ",
        numInTrunks);
    check(numPaths > 5000);
    check(numOffGround == 0);
    check(numInBuildings == 0);
    check(numInPosts == 0);
    check(numInTrunks == 0);
};

auto tShape = test("Crossings/peopleWaitBehindTheKerbAndCrossOnTheLeft") = []
{
    forEveryPath(
        [](const Crossing& crossing, const CrossingPath& path)
        {
            auto road = path.farKerb - path.nearKerb;
            auto start = pointAt(path, path.nearKerb);
            auto left = PlanVector {path.direction.z, -path.direction.x};
            auto metresLeft = (start.x - crossing.centre.x) * left.x
                              + (start.z - crossing.centre.z) * left.z;

            check(path.waitingPoint >= 8.0);
            check(path.length() - path.farWaitingPoint >= 7.0);
            check(isNear(path.nearKerb - path.waitingPoint, 0.67, 0.02));
            check(isNear(path.farWaitingPoint - path.farKerb, 0.67, 0.02));
            check(road > 2.0 && road <= 26.8);
            check(metresLeft > 0.4 && metresLeft < crossing.halfDepth);
        });

    for (auto& crossing: cityCrossings().getCrossings())
        if (crossing.paths.size() == 2)
            check(isNear(
                crossing.paths[0].direction.x * crossing.paths[1].direction.x
                    + crossing.paths[0].direction.z * crossing.paths[1].direction.z,
                -1.0,
                0.000001));
};

auto tSpread = test("Crossings/nobodyWaitsWhereAnotherCrossingsPeopleDo") = []
{
    constexpr auto furthestThatCouldMeet = 40.0;

    for (auto first = 0; first < cityCrossings().getCrossings().size(); ++first)
    {
        auto centre = cityCrossings()[first].centre.rounded();

        for (auto second:
             cityCrossings().crossingsNear(centre, furthestThatCouldMeet))
            if (first < second)
                for (auto& one: cityCrossings()[first].paths)
                    for (auto& other: cityCrossings()[second].paths)
                        check(metresBetween(pointAt(one, one.waitingPoint),
                                            pointAt(other, other.waitingPoint))
                              > 0.8);
    }
};

auto tWalkSignal = test("Crossings/peopleSetOffInTheFirstSecondsOfTheirGreen") = []
{
    check(secondsLeftToCross(StreetAxis::Crosstown, 0.0) == 42.0);
    check(secondsLeftToCross(StreetAxis::Crosstown, 27.0) == 15.0);
    check(secondsLeftToCross(StreetAxis::Crosstown, 28.0) == 0.0);
    check(secondsLeftToCross(StreetAxis::Crosstown, 44.0) == 0.0);
    check(secondsLeftToCross(StreetAxis::Uptown, 0.0) == 0.0);
    check(secondsLeftToCross(StreetAxis::Uptown, 44.0) == 42.0);
    check(secondsLeftToCross(StreetAxis::Uptown, 71.0) == 15.0);
    check(secondsLeftToCross(StreetAxis::Uptown, 72.0) == 0.0);
    check(secondsLeftToCross(StreetAxis::Crosstown, 88.0 * 1000.0) == 42.0);
    check(secondsLeftToCross(StreetAxis::Uptown, -44.0) == 42.0);
};

void checkSignalsAt(const Crossing& crossing, StreetAxis carsAxis)
{
    using blendiny::Traffic::lightFor;
    using blendiny::Traffic::signalPhaseAt;

    for (auto second = 0; second < (int) blendiny::Traffic::signalCycleSeconds;
         ++second)
    {
        auto secondsLeft = secondsLeftToCross(crossing.axis, second);

        if (secondsLeft == 0.0)
            continue;

        check(lightFor(crossing.axis, signalPhaseAt(second)) == SignalLight::Green);

        for (auto passed = 0.0; passed < secondsLeft; passed += 0.5)
            check(lightFor(carsAxis, signalPhaseAt(second + passed))
                  == SignalLight::Red);
    }
}

auto tSignals = test("Crossings/carsAcrossThemHaveRedUntilPeopleAreOver") = []
{
    constexpr auto radius = 250.0;

    for (auto point: viewpoints)
    {
        auto numRoads = 0;
        auto near = cityCrossings().crossingsNear(point, radius);

        for (auto index: near)
        {
            auto& crossing = cityCrossings()[index];

            for (auto road: roadsOver(crossing))
            {
                checkSignalsAt(crossing, cityRoads()[road].axis);
                ++numRoads;
            }
        }

        LOG("x ",
            point.x,
            " z ",
            point.z,
            ": ",
            near.size(),
            " crossings, ",
            numRoads,
            " lanes over them");
        check(numRoads >= 4);
    }
};

auto tSoho = test("Crossings/peopleCrossAtSohosJunctions") = []
{
    auto spans = sohoCrosswalkSpans(blendiny::World::Soho::embedded());
    check(spans.size() == 79);

    constexpr auto greeneAndSpring = PointXZ {0.f, -154.f};
    check(cityCrossings().crossingsNear(greeneAndSpring, 20.0).size() == 4);
};

auto tNear = test("Crossings/crossingsNearFindsTheNearestFirst") = []
{
    for (auto point: viewpoints)
    {
        auto near = cityCrossings().crossingsNear(point, liveRadius);

        auto metresTo = [&](CrossingIndex index)
        { return metresBetween(cityCrossings()[index].centre, {point.x, point.z}); };

        auto numInRange = 0;

        for (auto index = 0; index < cityCrossings().getCrossings().size(); ++index)
            numInRange += metresTo(index) <= liveRadius;

        check(near.size() == numInRange);
        check(std::ranges::is_sorted(near, {}, metresTo));
    }
};
} // namespace CrossingsTests
