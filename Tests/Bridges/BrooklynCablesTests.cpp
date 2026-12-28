#include "Common.h"

#include <blendiny/Bridges/Brooklyn.h>

#include <eacp/Core/Utils/Logging.h>

#include <algorithm>
#include <limits>

namespace BrooklynCablesTests
{
using namespace BridgeTestTools;
using eacp::LOG;
using Landmarks::ThinBar;

constexpr auto cableThickness = 0.4f;
constexpr auto hangerThickness = 0.064f;
constexpr auto stayThickness = 0.084f;
constexpr auto tolerance = 0.05f;

const Bridge& brooklynBridge()
{
    return *std::ranges::find(bridges(), "Brooklyn Bridge", &Bridge::name);
}

eacp::Vector<ThinBar> roundBarsOf(float thickness)
{
    auto wanted = eacp::Vector<ThinBar> {};

    for (auto& piece: brooklynBridge().pieces)
        for (auto& bar: piece.bars)
            if (bar.isRound && bar.thickness == thickness)
                wanted.add(bar);

    return wanted;
}

float distanceToClosest(const eacp::Vector<ThinBar>& bars, const Vec3& point)
{
    auto closest = std::numeric_limits<float>::max();

    for (auto& bar: bars)
    {
        auto along = bar.to - bar.from;
        auto share =
            std::clamp(dot(point - bar.from, along) / dot(along, along), 0.f, 1.f);
        closest = std::min(closest, length(bar.from + along * share - point));
    }

    return closest;
}

bool isInsideTheDeck(const Vec3& point)
{
    auto& bridge = brooklynBridge();
    auto station = bridge.middle - point.z;
    auto belowRoad = bridge.road.heightAt(station) - point.y;

    return belowRoad > 0.02f && belowRoad < Bridges::brooklynRoadDepthAt(station)
           && std::abs(point.x) < bridge.halfWidth;
}

// Heights above sea level and offsets, from Blendi's districts/brooklyn.js.
auto tCables = test("BrooklynCables/cablesPassOverTheTowersAsSurveyed") = []
{
    struct Surveyed
    {
        float station = 0.f;
        float height = 0.f;
        float inner = 0.f;
        float outer = 0.f;
    };

    auto& bridge = brooklynBridge();
    auto cables = roundBarsOf(cableThickness);
    auto farthest = 0.f;

    for (auto [station, height, inner, outer]:
         {Surveyed {514.936f, 28.82f, 2.54f, 12.83f},
          Surveyed {798.4f, 83.36f, 2.16f, 14.36f},
          Surveyed {1041.554f, 44.47f, 2.54f, 12.83f},
          Surveyed {1284.7084f, 83.36f, 2.16f, 14.36f},
          Surveyed {1568.1724f, 28.82f, 2.54f, 12.83f}})
        for (auto side: {-1.f, 1.f})
            for (auto offset: {inner, outer})
                farthest =
                    std::max(farthest,
                             distanceToClosest(
                                 cables, bridge.at(side * offset, height, station)));

    LOG("Brooklyn's cables are within ", farthest, " m of the survey");
    check(farthest < tolerance);
};

auto tHangers = test("BrooklynCables/hangersEndOnACableAndInTheDeck") = []
{
    auto cables = roundBarsOf(cableThickness);
    auto hangers = roundBarsOf(hangerThickness);
    auto numLoose = 0;

    for (auto& hanger: hangers)
    {
        numLoose += distanceToClosest(cables, hanger.to) > tolerance;
        numLoose += !isInsideTheDeck(hanger.from);
    }

    LOG("Brooklyn has ", hangers.size(), " hangers");
    check(hangers.size() > 1300);
    check(numLoose == 0);
};

auto tStays = test("BrooklynCables/staysMeetTheTowersAndTheRoad") = []
{
    constexpr auto numStays = 25;

    auto& bridge = brooklynBridge();
    auto stays = roundBarsOf(stayThickness);
    auto numOutsideTheDeck = 0;
    auto farthest = 0.f;

    for (auto& stay: stays)
        numOutsideTheDeck += !isInsideTheDeck(stay.from);

    auto expectAt = [&](const Vec3& point)
    { farthest = std::max(farthest, distanceToClosest(stays, point)); };

    for (auto tower: {bridge.ends.nearTower, bridge.ends.farTower})
        for (auto direction: {-1.f, 1.f})
            for (auto side: {-1.f, 1.f})
                for (auto index = 1; index < numStays; ++index)
                {
                    auto share = (float) index / (float) (numStays - 1);
                    auto top = 77.57f + 3.11f * share;
                    auto atTower = tower + direction * 4.79f;
                    auto inner = tower + direction * std::lerp(35.f, 183.f, share);
                    auto outer = tower + direction * std::lerp(20.f, 183.f, share);

                    expectAt(bridge.at(side * 1.84f, top, atTower));
                    expectAt(bridge.at(side * 14.68f, top, atTower));
                    expectAt(bridge.at(
                        side * 2.59f, bridge.road.heightAt(inner) + 0.41f, inner));
                    expectAt(bridge.at(
                        side * 12.89f, bridge.road.heightAt(outer) + 0.41f, outer));
                }

    LOG("Brooklyn has ", stays.size(), " stays, within ", farthest, " m");
    check(stays.size() == 8 * numStays + 8 * (numStays - 1));
    check(numOutsideTheDeck == 0);
    check(farthest < tolerance);
};

struct HeadRoom
{
    float left = 0.f;
    float right = 0.f;
    float bottom = 0.f;
    float top = 0.f;

    bool contains(const Vec3& point, float margin) const
    {
        return point.x > left - margin && point.x < right + margin
               && point.y > bottom - margin && point.y < top + margin;
    }
};

auto tClear = test("BrooklynCables/nothingThinCrossesTheRoadsOrThePromenade") = []
{
    constexpr auto step = 0.1f;
    constexpr auto innerKerb = 3.235f;
    constexpr auto outerKerb = 12.165f;

    // Of Blendi's walkers from the promenade's edge.
    constexpr auto walkersInset = 0.145f;

    auto& bridge = brooklynBridge();
    auto numInRoads = 0;
    auto numInPromenade = 0;

    for (auto& piece: bridge.pieces)
        for (auto& bar: piece.bars)
        {
            auto numSteps = (int) std::ceil(length(bar.to - bar.from) / step);
            auto isInRoad = false;
            auto isInPromenade = false;

            for (auto index = 0; index <= numSteps; ++index)
            {
                auto point =
                    bar.from
                    + (bar.to - bar.from) * ((float) index / (float) numSteps);
                auto station = bridge.middle - point.z;
                auto road = bridge.road.heightAt(station);
                auto floor = Bridges::brooklynPromenadeAt(bridge, station);
                auto halfWidth =
                    Bridges::brooklynPromenadeHalfWidthAt(station) - walkersInset;
                auto margin = bar.thickness * 0.5f;

                for (auto [left, right]: {std::pair {-outerKerb, -innerKerb},
                                          std::pair {innerKerb, outerKerb}})
                    isInRoad |=
                        station > Bridges::brooklynMainRoadStart
                        && HeadRoom {left, right, road + 0.3f, road + 3.f}.contains(
                            point, margin);

                isInPromenade |=
                    HeadRoom {-halfWidth, halfWidth, floor + 0.3f, floor + 2.2f}
                        .contains(point, margin);
            }

            if (isInRoad || isInPromenade)
                LOG("A bar ",
                    bar.thickness,
                    " m thick is in the way at station ",
                    bridge.middle - bar.from.z,
                    ", offset ",
                    bar.from.x);

            numInRoads += isInRoad;
            numInPromenade += isInPromenade;
        }

    check(numInRoads == 0);
    check(numInPromenade == 0);
};
} // namespace BrooklynCablesTests
