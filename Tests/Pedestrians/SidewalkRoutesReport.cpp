#include "Common.h"

#include <chrono>
#include <cstdio>

using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::World::PointXZ;

namespace
{
template <typename Work>
double averageMilliseconds(int numRuns, Work&& work)
{
    using Clock = std::chrono::steady_clock;
    auto start = Clock::now();

    for (auto run = 0; run < numRuns; ++run)
        work(run);

    auto elapsed = std::chrono::duration<double, std::milli> {Clock::now() - start};
    return elapsed.count() / numRuns;
}

void reportSeams()
{
    constexpr auto widestQuietSeam = 0.1;
    auto numHoles = 0;
    auto numOverlaps = 0;
    auto numShort = 0;
    auto widestSeam = 0.0;

    for (auto& route: cityRoutes().getRoutes())
    {
        for (auto& seam: seamsWiderThan(route, widestQuietSeam))
            std::printf("seam: route %d at %.1f m, %.3f m apart, x %.1f z %.1f\n",
                        seam.route,
                        seam.distance,
                        seam.metresApart,
                        seam.position.x,
                        seam.position.z);

        for (auto index = 1; index < route.legs.size(); ++index)
        {
            auto end = route.legs[index - 1].endDistance;
            auto gap = route.legs[index].startDistance - end;
            numHoles += gap > 0.0;
            numOverlaps += gap < 0.0;

            if (gap != 0.0)
                std::printf(
                    "hole: route %d at %.1f m, %.1f m\n", route.id, end, gap);
        }

        for (auto& seam: seamsWiderThan(route, 0.0))
            widestSeam = std::max(widestSeam, seam.metresApart);

        numShort += route.legs.back().endDistance < route.length;
    }

    std::printf("holes %d, overlaps %d, routes that stop short %d\n",
                numHoles,
                numOverlaps,
                numShort);
    std::printf("widest seam %.3f m\n", widestSeam);
}

void reportTurns()
{
    constexpr auto quickChange = 0.15;
    auto& routes = cityRoutes();

    for (auto index = 0; index < routes.getRoutes().size(); ++index)
    {
        if (routes[index].isLoop)
            continue;

        auto walker = RouteWalker {index, 0};
        auto step = largestStepAtTurns(routes, walker);

        if (step.change > quickChange)
            std::printf("quick turn: route %d, %.3f m + rad in %.2f s, jump %.5f\n",
                        routes[index].id,
                        step.change,
                        turnStepSeconds,
                        jumpWithin(routes, walker, step));
    }
}

void reportTimes()
{
    auto numRoutes = 0;
    auto building = averageMilliseconds(20,
                                        [&](int)
                                        {
                                            auto routes =
                                                SidewalkRoutes {cityTiles()};
                                            numRoutes += routes.getRoutes().size();
                                        });
    std::printf("building all routes: %.2f ms (%d)\n", building, numRoutes / 20);

    for (auto centre: {PointXZ {-700.f, -3900.f}, PointXZ {-1400.f, -10400.f}})
    {
        constexpr auto numRuns = 2000;
        auto numFound = 0;
        auto posing = averageMilliseconds(
            numRuns,
            [&](int run)
            { numFound += cityRoutes().walkersNear(centre, 123.0, run).size(); });

        std::printf("walkers within 123 m of x %.0f z %.0f: %.4f ms, %d walkers\n",
                    centre.x,
                    centre.z,
                    posing,
                    numFound / numRuns);
    }
}
} // namespace

int main()
{
    reportSeams();
    reportTurns();
    reportTimes();
}
