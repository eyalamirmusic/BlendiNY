#include "CrossingsCommon.h"

#include <chrono>
#include <cstdio>

using namespace blendiny::Pedestrians;
using namespace PedestriansTests;
using blendiny::Traffic::StreetAxis;

namespace
{
constexpr auto reasonNames = std::array {"no kerb",
                                         "post at the kerb",
                                         "waiting place taken",
                                         "no sidewalk route",
                                         "sidewalk route ends",
                                         "off the sidewalk",
                                         "inside a building",
                                         "post in the way",
                                         "road too wide",
                                         "road interrupted"};
static_assert(reasonNames.size() == numNoPathReasons);

template <typename Work>
double millisecondsFor(Work&& work)
{
    auto start = std::chrono::steady_clock::now();
    work();
    auto elapsed = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::milli> {elapsed}.count();
}

void reportCounts(const char* name, const CrossingCounts& counts)
{
    std::printf("%s: %d candidates, %d replaced, %d not whole, %d with one path, "
                "%d with two\n",
                name,
                counts.candidates,
                counts.replaced,
                counts.notWhole,
                counts.withOnePath,
                counts.withTwoPaths);

    for (auto reason = 0; reason < (int) numNoPathReasons; ++reason)
        std::printf("  %s: %d directions\n",
                    reasonNames[(std::size_t) reason],
                    counts.of((NoPathReason) reason));
}

void reportSoho()
{
    auto spans = sohoCrosswalkSpans(blendiny::World::Soho::embedded());
    auto finder =
        CrossingPathFinder {tilesWithSoho(), worldWithPosts(), sohoRoutes()};

    for (auto& span: spans)
        for (auto isForwards: {true, false})
        {
            auto result = finder.pathAcross(span, isForwards);

            if (auto* reason = std::get_if<NoPathReason>(&result))
                std::printf("SoHo, x %.1f z %.1f, %s %s: %s\n",
                            span.centre.x,
                            span.centre.z,
                            isForwards ? "towards" : "from",
                            span.axis == StreetAxis::Crosstown ? "east" : "south",
                            reasonNames[(std::size_t) *reason]);
        }
}

void reportSignals()
{
    auto numAgreeing = 0;
    auto numDisagreeing = 0;

    for (auto& crossing: cityCrossings().getCrossings())
        for (auto index: roadsOver(crossing))
        {
            auto& road = cityRoads()[index];

            if (road.axis != crossing.axis)
            {
                ++numAgreeing;
                continue;
            }

            if (numDisagreeing++ < 20)
                std::printf("lane %d has the same green as the people it crosses at "
                            "x %.1f z %.1f\n",
                            road.id,
                            crossing.centre.x,
                            crossing.centre.z);
        }

    std::printf("%d lanes have red while people cross them, %d have green\n",
                numAgreeing,
                numDisagreeing);
}

void reportTimes()
{
    constexpr auto numRuns = 3;
    constexpr auto radius = 67.0;

    // So that they are not measured.
    worldWithPosts();
    sohoRoutes();
    auto soho = blendiny::World::Soho::embedded();

    for (auto run = 0; run < numRuns; ++run)
    {
        auto toBuildGround = millisecondsFor(
            []
            { auto ground = blendiny::Movement::GroundLevels {tilesWithSoho()}; });
        std::printf("the ground that they look at: %.1f ms\n", toBuildGround);

        auto toBuild = millisecondsFor(
            [&]
            {
                auto crossings = Crossings {
                    tilesWithSoho(), worldWithPosts(), sohoRoutes(), soho};
            });
        auto toSurvey = millisecondsFor(
            [&]
            { crosswalkSpansOf(tilesWithSoho(), worldWithPosts().getGround()); });
        std::printf("building: %.1f ms, of which %.1f ms for the spans\n",
                    toBuild,
                    toSurvey);
    }

    auto& crossings = cityCrossings();
    auto numCrossings = crossings.getCrossings().size();
    auto numFound = 0;
    auto most = 0;
    auto toFind = millisecondsFor(
        [&]
        {
            for (auto& crossing: crossings.getCrossings())
            {
                auto near =
                    crossings.crossingsNear(crossing.centre.rounded(), radius);
                numFound += near.size();
                most = std::max(most, near.size());
            }
        });

    std::printf("finding those within %.0f m: %.2f us, %.1f found on average, at "
                "most %d\n",
                radius,
                toFind * 1000.0 / numCrossings,
                (double) numFound / numCrossings,
                most);
}
} // namespace

int main()
{
    reportCounts(
        "the archive alone",
        Crossings {cityTiles(), worldWithPosts(), cityRoutes()}.getCounts());
    reportCounts("with SoHo", cityCrossings().getCounts());
    reportSoho();
    reportSignals();
    reportTimes();
}
