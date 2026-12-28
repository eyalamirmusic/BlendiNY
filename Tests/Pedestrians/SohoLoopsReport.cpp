#include "SohoCommon.h"

#include <blendiny/City/SolidPosts.h>
#include <blendiny/World/SohoSignals.h>

#include <chrono>
#include <cstdio>
#include <limits>

using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::Movement::Posts;
using blendiny::World::PointXZ;
using blendiny::World::Tile;

namespace
{
// Metres from the surface of a post or a trunk.
constexpr auto closest = 0.25;

const eacp::Vector<Tile>& tilesOfSoho()
{
    static const auto tiles = []
    {
        auto all = cityTiles();
        blendiny::World::addSohoSignals(all);
        auto near = eacp::Vector<Tile> {};

        for (auto& tile: all)
            if (tile.key.i >= -3 && tile.key.i <= 2 && tile.key.j >= -4
                && tile.key.j <= 1)
                near.add(tile);

        return near;
    }();
    return tiles;
}

Posts trunksOf(const eacp::Vector<Tile>& tiles)
{
    auto trunks = eacp::Vector<blendiny::Movement::Post> {};

    for (auto& tile: tiles)
        for (auto& tree: tile.trees)
            trunks.add({.position = {tree.position.x, tree.position.z},
                        .radius = tree.trunkDiameter.value_or(0.2f) * 0.5});

    return Posts {trunks};
}

struct Approach
{
    double metres = std::numeric_limits<double>::max();
    PointXZ walker;
};

// Of any walker's middle to an obstacle's surface.
Approach closestApproach(const Posts& posts)
{
    auto isWithin = [&](PointXZ point, double clearance)
    { return posts.isWithin({point.x, point.z}, clearance); };

    auto nearest = Approach {3.0, {}};

    for (auto index = firstSohoLoop(); index < sohoRoutes().getRoutes().size();
         ++index)
        for (auto time = 0.0; time < 400.0; time += 0.1)
        {
            auto position = sohoRoutes().poseAt({index, 0}, time)->position;

            while (nearest.metres > 0.0 && isWithin(position, nearest.metres))
                nearest = {nearest.metres - 0.01, position};
        }

    return nearest;
}

void reportApproaches(const char* name, const Posts& posts)
{
    for (auto index = firstSohoLoop(); index < sohoRoutes().getRoutes().size();
         ++index)
    {
        for (auto walker = 0; walker < sohoRoutes()[index].numWalkers(); ++walker)
        {
            auto wasClose = false;

            for (auto time = 0.0; time < 400.0; time += 0.1)
            {
                auto position = sohoRoutes().poseAt({index, walker}, time)->position;
                auto point = blendiny::Movement::PlanVector {position.x, position.z};
                auto isClose = posts.isWithin(point, closest);

                if (isClose && !wasClose)
                    std::printf(
                        "loop %d walker %d comes near one of the %s at x %.2f z "
                        "%.2f\n",
                        index - firstSohoLoop(),
                        walker,
                        name,
                        position.x,
                        position.z);

                wasClose = isClose;
            }
        }
    }

    auto nearest = closestApproach(posts);
    std::printf("%d %s, the closest %.2f m from a walker at x %.2f z %.2f\n",
                posts.size(),
                name,
                nearest.metres,
                nearest.walker.x,
                nearest.walker.z);
}

// The room between the block's two loops, where they are closest.
void reportTightPlaces()
{
    for (auto index = firstSohoLoop(); index < sohoRoutes().getRoutes().size();
         index += 2)
    {
        auto& inner = sohoRoutes()[index];
        auto& outer = sohoRoutes()[index + 1];
        auto nearest = Approach {};
        auto tightLength = 0.0;

        for (auto& leg: inner.legs)
        {
            auto metres = std::numeric_limits<double>::max();

            for (auto& other: outer.legs)
                metres = std::min(metres, distanceBetween(leg.start, other.start));

            if (metres < nearest.metres)
                nearest = {metres, leg.start};

            if (metres < 0.5)
                tightLength += leg.endDistance - leg.startDistance;
        }

        std::printf("block %d: %d walkers on %.1f and %.1f m, loops %.2f m apart at "
                    "x %.2f z %.2f, under 0.5 m for %.0f m\n",
                    (index - firstSohoLoop()) / 2,
                    inner.numWalkers() + outer.numWalkers(),
                    inner.length,
                    outer.length,
                    nearest.metres,
                    nearest.walker.x,
                    nearest.walker.z,
                    tightLength);
    }
}

void reportBuildingTime()
{
    constexpr auto numRuns = 10;
    auto soho = blendiny::World::Soho::embedded();
    auto start = std::chrono::steady_clock::now();
    auto numLegs = 0;

    for (auto run = 0; run < numRuns; ++run)
        for (auto& loop: sohoLoops(soho, sohoWorld().getFootprints()))
            numLegs += loop.legs.size();

    auto elapsed = std::chrono::steady_clock::now() - start;
    std::printf("making the loops: %.2f ms, %d legs\n",
                std::chrono::duration<double, std::milli> {elapsed}.count()
                    / numRuns,
                numLegs / numRuns);
}
} // namespace

int main()
{
    reportTightPlaces();
    reportApproaches("posts", blendiny::City::solidPostsOf(tilesOfSoho()));
    reportApproaches("trees", trunksOf(tilesOfSoho()));
    reportBuildingTime();
}
