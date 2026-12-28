#include "SohoCommon.h"

using namespace nano;
using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;

namespace SohoLoopsTests
{
// Longer than the slowest walker takes for the longest loop.
constexpr auto secondsRoundALoop = 400;

template <typename Check>
void forEveryLoop(Check&& checkLoop)
{
    for (auto index = firstSohoLoop(); index < sohoRoutes().getRoutes().size();
         ++index)
        checkLoop(index);
}

template <typename Check>
void forEveryWalker(Check&& checkWalker)
{
    forEveryLoop(
        [&](RouteIndex loop)
        {
            for (auto walker = 0; walker < sohoRoutes()[loop].numWalkers(); ++walker)
                checkWalker(RouteWalker {loop, walker});
        });
}

bool isInnerLoop(RouteIndex loop)
{
    return (loop - firstSohoLoop()) % 2 == 0;
}

bool isOnPavement(PointXZ point)
{
    auto ground = sohoWorld().getGround().levelAt(point);
    return ground && ground->surface == (int) blendiny::World::Surface::Flags;
}

bool touchesAWall(PointXZ point)
{
    constexpr auto reach = 0.2;
    constexpr auto numDirections = 8;

    for (auto direction = 0; direction < numDirections; ++direction)
    {
        auto angle = 2.0 * std::numbers::pi * direction / numDirections;
        auto side = PointXZ {(float) (point.x + reach * std::sin(angle)),
                             (float) (point.z + reach * std::cos(angle))};

        if (sohoWorld().getFootprints().contains(side))
            return true;
    }

    return false;
}

auto tCounts = test("SohoLoops/about560PeopleGoRoundTwelveBlocks") = []
{
    auto& routes = sohoRoutes();
    auto numWalkers = 0;
    auto length = 0.0;

    check(routes.getRoutes().size() == cityRoutes().getRoutes().size() + 24);
    check(std::ranges::is_sorted(routes.getRoutes(), {}, &SidewalkRoute::id));
    check(routes.find(firstSohoLoopId) == firstSohoLoop());

    forEveryLoop(
        [&](RouteIndex index)
        {
            auto& loop = routes[index];
            check(loop.isLoop);
            check(loop.numStreams() == 1);
            check(seamsWiderThan(loop, 0.001).empty());
            numWalkers += loop.numWalkers();
            length += loop.length;
        });

    LOG("SoHo's loops have ", numWalkers, " walkers on ", length, " m");
    check(numWalkers >= 550 && numWalkers <= 570);
};

auto tPavement = test("SohoLoops/everyoneStaysOnThePavementOutsideBuildings") = []
{
    auto numHidden = 0;
    auto numOffPavement = 0;
    auto numInBuildings = 0;
    auto numTouchingWalls = 0;

    forEveryWalker(
        [&](RouteWalker walker)
        {
            for (auto second = 0; second < secondsRoundALoop; ++second)
            {
                auto pose = sohoRoutes().poseAt(walker, second);

                if (!pose)
                {
                    ++numHidden;
                    continue;
                }

                numOffPavement += !isOnPavement(pose->position);
                numInBuildings +=
                    sohoWorld().getFootprints().contains(pose->position);
                numTouchingWalls += touchesAWall(pose->position);
            }
        });

    check(numHidden == 0);
    check(numOffPavement == 0);
    check(numInBuildings == 0);
    check(numTouchingWalls == 0);
};

auto tSmooth = test("SohoLoops/nobodyJumpsOrTurnsSharply") = []
{
    constexpr auto step = 0.05;
    auto furthest = 0.0;
    auto sharpest = 0.0;

    forEveryLoop(
        [&](RouteIndex loop)
        {
            auto previous = sohoRoutes().poseAt({loop, 0}, 0.0);

            for (auto time = step; time < secondsRoundALoop; time += step)
            {
                auto pose = sohoRoutes().poseAt({loop, 0}, time);
                furthest = std::max(
                    furthest, distanceBetween(pose->position, previous->position));
                sharpest = std::max(sharpest,
                                    angleBetween(pose->heading, previous->heading));
                previous = pose;
            }
        });

    LOG("In 0.05 s they walk up to ", furthest, " m and turn ", sharpest, " rad");
    check(furthest < 0.09);
    check(sharpest < 0.08);
};

auto tSides = test("SohoLoops/theInnerLoopGoesClockwiseAndTheOuterTheOtherWay") = []
{
    forEveryWalker(
        [](RouteWalker walker)
        {
            auto pose = sohoRoutes().poseAt(walker, 0.0);
            auto& loop = sohoRoutes()[walker.route];
            auto east = pose->position.x - (loop.lowest.x + loop.highest.x) * 0.5;
            auto south = pose->position.z - (loop.lowest.z + loop.highest.z) * 0.5;
            auto isClockwise =
                east * std::cos(pose->heading) - south * std::sin(pose->heading)
                > 0.0;

            check(isClockwise == isInnerLoop(walker.route));
        });
};

auto tNested = test("SohoLoops/theOuterLoopIsNearerToTheKerb") = []
{
    forEveryLoop(
        [](RouteIndex index)
        {
            if (!isInnerLoop(index))
                return;

            auto& inner = sohoRoutes()[index];
            auto& outer = sohoRoutes()[index + 1];
            check(outer.lowest.x < inner.lowest.x);
            check(outer.lowest.z < inner.lowest.z);
            check(outer.highest.x > inner.highest.x);
            check(outer.highest.z > inner.highest.z);
        });
};

auto tFound = test("SohoLoops/walkersNearFindsThem") = []
{
    constexpr auto greeneStreet = PointXZ {0.f, -73.f};
    check(cityRoutes().walkersNear(greeneStreet, 60.0, 0.0).empty());
    check(sohoRoutes().walkersNear(greeneStreet, 60.0, 0.0).size() > 30);
};
} // namespace SohoLoopsTests
