#include "QueensboroTowers.h"

#include "Supports.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md. The bracing follows the leaning legs, which it
// misses there, and the finials are 14 cm taller, up to the tower's top.
namespace
{
constexpr auto queensboroSideOffset = 10.26f;

struct QueensboroBar
{
    Vec3 from;
    Vec3 to;
    float thickness = 0.f;
};

// The upper half of an ellipse across the bridge, with a square section.
struct QueensboroArch
{
    float station = 0.f;
    float springing = 0.f;
    float halfWidth = 0.f;
    float rise = 0.f;
    float thickness = 0.f;
};

class QueensboroTowerBuilder
{
public:
    QueensboroTowerBuilder(Bridge& bridgeToUse, const QueensboroTower& towerToBuild)
        : bridge(bridgeToUse)
        , tower(towerToBuild)
        , road(bridge.road.heightAt(tower.station))
    {
    }

    void addPiers(const World::Terrain& terrain)
    {
        for (auto side: {-1.f, 1.f})
            addPierAt(side * queensboroSideOffset, terrain);

        for (auto end: {-1.f, 1.f})
            addArch({.station = tower.station + end * 5.25f,
                     .springing = road - 15.f,
                     .halfWidth = 6.63f,
                     .rise = 9.11f,
                     .thickness = 2.98f},
                    masonry);
    }

    void addSteel()
    {
        for (auto side: {-1.f, 1.f})
        {
            auto offset = side * queensboroSideOffset;
            addLegs(offset);
            addSideBracing(offset);
            addHead(offset);
        }

        for (auto end: {-1.f, 1.f})
            addPortal(end);
    }

private:
    void addPierAt(float offset, const World::Terrain& terrain)
    {
        constexpr auto foot = -3.245f;
        constexpr auto width = 10.07f;
        constexpr auto length = 11.76f;
        constexpr auto lipWidth = 10.95f;
        constexpr auto lipLength = 12.36f;
        constexpr auto lipHeight = 1.24f;
        constexpr auto lowestLip = 3.f;

        auto station = tower.station;
        auto top = road - 1.66f;
        auto lowestGround = 1000.f;

        for (auto end: {-0.5f, 0.5f})
            for (auto side: {-0.5f, 0.5f})
                lowestGround =
                    std::min(lowestGround,
                             terrain.heightAt(bridge.worldAt(
                                 offset + side * width, station + end * length)));

        addStone(bridge,
                 station,
                 offset,
                 (foot + top) * 0.5f,
                 {width, top - foot, length});

        for (auto height: {lowestLip, road * 0.49f, top})
            if (height + lipHeight * 0.5f > lowestGround)
                addStone(bridge,
                         station,
                         offset,
                         height,
                         {lipWidth, lipHeight, lipLength},
                         masonryLip);

        auto isLipBare = lowestLip + lipHeight * 0.5f > lowestGround;
        bridge.footprints.add({station,
                               offset,
                               isLipBare ? lipLength : length,
                               isLipBare ? lipWidth : width,
                               top});
    }

    float legFoot() const { return road - 2.f; }
    float legHead() const { return tower.top - 4.92f; }

    // From the tower's middle to a leg's, along the bridge.
    float legReachAt(float height) const
    {
        auto share = (height - legFoot()) / (legHead() - legFoot());
        return std::lerp(5.f, 2.85f, share);
    }

    // `end` is -1 for the legs towards Manhattan and 1 for the others.
    Vec3 onLeg(float offset, float height, float end) const
    {
        return bridge.at(offset, height, tower.station + end * legReachAt(height));
    }

    void addLegs(float offset)
    {
        for (auto end: {-1.f, 1.f})
            addBar({onLeg(offset, legFoot(), end),
                    onLeg(offset, legHead(), end),
                    1.22f},
                   bridge.steel.plain);
    }

    void addSideBracing(float offset)
    {
        constexpr auto numPanels = 5;

        for (auto panel = 0; panel < numPanels; ++panel)
        {
            auto low = std::lerp(road, legHead(), (float) panel / (float) numPanels);
            auto high =
                std::lerp(road, legHead(), (float) (panel + 1) / (float) numPanels);

            for (auto end: {-1.f, 1.f})
                addBar({onLeg(offset, low, end), onLeg(offset, high, -end), 0.5f},
                       bridge.steel.dark);
        }
    }

    void addHead(float offset)
    {
        auto top = tower.top;
        addBlock(offset, 0.f, top - 4.25f, {3.52f, 2.28f, 7.25f}, bridge.steel.edge);

        for (auto end: {-1.f, 1.f})
        {
            auto along = end * 2.16f;
            addBlock(offset,
                     along,
                     top - 2.45f,
                     {1.32f, 3.36f, 1.32f},
                     bridge.steel.dark);
            addBlock(offset,
                     along,
                     top - 0.44f,
                     {1.81f, 0.88f, 1.81f},
                     bridge.steel.edge);
        }
    }

    // Between the two sides, above the upper road.
    void addPortal(float end)
    {
        constexpr auto numPanels = 3;
        constexpr auto halfWidth = 10.f;

        auto lowest = road + 14.f;
        auto highest = tower.top - 6.f;

        for (auto panel = 0; panel < numPanels; ++panel)
        {
            auto low = std::lerp(lowest, highest, (float) panel / (float) numPanels);
            auto high =
                std::lerp(lowest, highest, (float) (panel + 1) / (float) numPanels);

            for (auto side: {-1.f, 1.f})
                addBar({onLeg(side * halfWidth, low, end),
                        onLeg(-side * halfWidth, high, end),
                        0.71f},
                       bridge.steel.plain);

            addBar(
                {onLeg(-halfWidth, high, end), onLeg(halfWidth, high, end), 1.22f},
                bridge.steel.edge);
        }

        constexpr auto archRise = 5.f;
        auto springing = road + 11.8f;
        auto reach = legReachAt(springing + archRise * 0.5f);
        addArch({.station = tower.station + end * reach,
                 .springing = springing,
                 .halfWidth = halfWidth,
                 .rise = archRise,
                 .thickness = 1.29f},
                bridge.steel.edge);
    }

    void addBar(const QueensboroBar& bar, SrgbColour colour)
    {
        bridge.add(tower.station,
                   {Landmarks::Beam {bar.from, bar.to, bar.thickness}, colour});
    }

    // `along` is from the tower's middle, and the size across, up and along.
    void addBlock(
        float offset, float along, float height, const Vec3& size, SrgbColour colour)
    {
        auto middle = bridge.at(offset, height, tower.station + along);
        bridge.add(tower.station, {Landmarks::box(middle, size), colour});
    }

    void addArch(const QueensboroArch& arch, SrgbColour colour)
    {
        constexpr auto numSteps = 16;

        auto half = arch.thickness * 0.5f;
        auto sweep = Landmarks::Sweep {.section = {{-half, -half, {}},
                                                   {-half, half, {}},
                                                   {half, half, {}},
                                                   {half, -half, {}}}};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto share = (float) step / (float) numSteps;
            auto turn = eacp::Maths::radians(180.f * share);
            auto across = -std::cos(turn);
            auto up = std::sin(turn);
            auto upwards = eacp::Maths::normalize(
                Vec3 {across * arch.rise, up * arch.halfWidth, 0.f});

            sweep.path.add({bridge.at(across * arch.halfWidth,
                                      arch.springing + up * arch.rise,
                                      arch.station),
                            upwards,
                            {0.f, 0.f, 1.f}});
        }

        bridge.add(tower.station, {std::move(sweep), colour});
    }

    Bridge& bridge;
    QueensboroTower tower;

    // The height of the lower one.
    float road = 0.f;
};
} // namespace

std::array<QueensboroTower, 4> queensboroTowers(const Bridge::Ends& ends)
{
    constexpr auto shoreTop = 101.65f;
    constexpr auto islandTop = 106.4f;

    return {{{ends.nearTower, shoreTop},
             {-23.1264f, islandTop},
             {168.8976f, islandTop},
             {ends.farTower, shoreTop}}};
}

void addQueensboroTowers(Bridge& bridge, const World::Terrain& terrain)
{
    for (auto& tower: queensboroTowers(bridge.ends))
    {
        auto builder = QueensboroTowerBuilder {bridge, tower};
        builder.addPiers(terrain);
        builder.addSteel();
    }
}
} // namespace blendiny::Bridges
