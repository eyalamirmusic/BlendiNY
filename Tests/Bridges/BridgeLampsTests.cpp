#include "Common.h"

#include <blendiny/Bridges/Brooklyn.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <array>

namespace BridgeLampsTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Landmarks::ThinBar;

constexpr auto roadPost = 0.19f;
constexpr auto roadArm = 0.16f;
constexpr auto pathPost = 0.117f;
constexpr auto pathArm = 0.168f;
constexpr auto brooklynPost = 0.144f;

// Of the bridges that share their lamps, from Blendi's districts/bridges.js.
struct SurveyedPaths
{
    int bridge = 0;
    float offset = 0.f;
    float halfWidth = 0.f;
    float rise = 0.f;
    float kerb = 0.f;
};

constexpr auto surveyedPaths =
    std::to_array<SurveyedPaths>({{0, 2.55f, 2.17f, 6.55f, 17.6f},
                                  {1, 13.84f, 1.325f, 0.f, 9.12f},
                                  {2, 16.77f, 1.325f, 8.3f, 15.23f}});

eacp::Vector<ThinBar> barsOf(const Bridge& bridge, float thickness)
{
    auto wanted = eacp::Vector<ThinBar> {};

    for (auto& piece: bridge.pieces)
        for (auto& bar: piece.bars)
            if (bar.thickness == thickness)
                wanted.add(bar);

    return wanted;
}

// Without those on the other side.
eacp::Vector<float> stationsOnTheRight(const Bridge& bridge, float thickness)
{
    auto stations = eacp::Vector<float> {};

    for (auto& bar: barsOf(bridge, thickness))
        if (bar.from.x > 0.f)
            stations.add(bridge.middle - bar.from.z);

    std::ranges::sort(stations);
    return stations;
}

auto tSpacing = test("BridgeLamps/standAtTheDecksStations") = []
{
    for (auto& paths: surveyedPaths)
    {
        auto& bridge = bridges()[paths.bridge];
        auto stations = bridge.deckStations();
        auto onRoad = stationsOnTheRight(bridge, roadPost);
        auto onPath = stationsOnTheRight(bridge, pathPost);

        LOG(bridge.name,
            " has ",
            onRoad.size() * 2,
            " lamps on its road and ",
            onPath.size() * 2,
            " on its paths");

        check(onPath.size() == stations.size() - 1);
        check(onRoad.size() == (stations.size() - 1) / 2);

        for (auto index = 0; index < onPath.size(); ++index)
            check(std::abs(onPath[index] - stations[index]) < 0.01f);

        for (auto index = 0; index < onRoad.size(); ++index)
            check(std::abs(onRoad[index] - stations[index * 2 + 1]) < 0.01f);
    }
};

auto tClear = test("BridgeLamps/leaveTheRoadsAndPathsClear") = []
{
    constexpr auto numSteps = 40;
    constexpr auto walkersInset = 0.145f;
    constexpr auto walkersHeight = 2.2f;
    constexpr auto trucksHeight = 5.f;
    constexpr auto kerbHalfWidth = 0.145f;

    for (auto& paths: surveyedPaths)
    {
        auto& bridge = bridges()[paths.bridge];
        auto numInTheWay = 0;

        for (auto thickness: {roadPost, roadArm, pathPost, pathArm})
            for (auto& bar: barsOf(bridge, thickness))
                for (auto step = 0; step <= numSteps; ++step)
                {
                    auto point =
                        bar.from
                        + (bar.to - bar.from) * ((float) step / (float) numSteps);
                    auto station = bridge.middle - point.z;
                    auto offset = std::abs(point.x);
                    auto separation = bridge.separationAt(station);
                    auto path =
                        bridge.road.heightAt(station) + paths.rise * separation;
                    auto half = thickness * 0.5f;

                    auto isOverPath = std::abs(offset - paths.offset) - half
                                      < paths.halfWidth - walkersInset;
                    auto isOverRoad = offset - half < paths.kerb - kerbHalfWidth;
                    auto abovePath = point.y - path;
                    auto aboveRoad = point.y - bridge.upperRoadAt(station);
                    auto isOfRoad = thickness == roadPost || thickness == roadArm;

                    numInTheWay +=
                        isOverPath && abovePath > 0.f && abovePath < walkersHeight;
                    numInTheWay += isOfRoad && isOverRoad && aboveRoad > 0.f
                                   && aboveRoad < trucksHeight;
                }

        check(numInTheWay == 0);
    }
};

auto tBrooklyn = test("BridgeLamps/brooklynsStandBesideThePromenade") = []
{
    constexpr auto first = 21.f;
    constexpr auto spacing = 22.08f;
    constexpr auto clearOfTowers = 35.f;

    auto& bridge = bridges()[3];
    auto posts = barsOf(bridge, brooklynPost);
    auto expected = 0;

    for (auto station = first; station < 1825.f; station += spacing)
        expected += Bridges::brooklynDistanceToTower(station) >= clearOfTowers;

    LOG("Brooklyn has ", posts.size(), " lamps");
    check(posts.size() == expected && expected > 70);

    for (auto& post: posts)
    {
        auto station = bridge.middle - post.from.z;
        auto number = std::round((station - first) / spacing);
        auto floor = Bridges::brooklynPromenadeAt(bridge, station);
        auto outside =
            std::abs(post.from.x) - Bridges::brooklynPromenadeHalfWidthAt(station);

        check(std::abs(station - first - spacing * number) < 0.01f);
        check(std::abs(outside - 0.075f) < 0.01f);
        check(post.from.y < floor && post.from.y > floor - 0.34f);
        check((post.from.x > 0.f) == ((int) number % 2 == 0));
    }
};
} // namespace BridgeLampsTests
