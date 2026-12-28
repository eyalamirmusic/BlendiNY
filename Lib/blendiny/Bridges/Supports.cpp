#include "Supports.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Bridges
{
// Ported from districts/bridges.js in Blendi's Manhattan, MIT License, Copyright (c)
// 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto underWater = -4.f;

// From the lower road down to the columns' heads.
constexpr auto headBelowRoad = 1.58f;

constexpr auto capHeight = 1.66f;
constexpr auto capLength = 2.11f;
constexpr auto capBelowHead = 0.41f;

struct Brace
{
    float fromOffset = 0.f;
    float fromHeight = 0.f;
    float toOffset = 0.f;
    float toHeight = 0.f;
    float thickness = 0.f;
};

void addBrace(Bridge& bridge, float station, const Brace& brace)
{
    bridge.add(
        station,
        {Landmarks::Beam {bridge.at(brace.fromOffset, brace.fromHeight, station),
                          bridge.at(brace.toOffset, brace.toHeight, station),
                          brace.thickness},
         masonry});
}

void addCap(Bridge& bridge, float station, float head, float width)
{
    bridge.add(station,
               {Landmarks::box(bridge.at(0.f, head - capBelowHead, station),
                               {width, capHeight, capLength}),
                bridge.steel.plain});
}

void addBlock(Bridge& bridge, const Footprint& footprint, float bottom)
{
    addStone(bridge,
             footprint.station,
             footprint.offset,
             (bottom + footprint.top) * 0.5f,
             {footprint.width, footprint.top - bottom, footprint.length});
}

// Solid for players and cars too.
void addColumn(Bridge& bridge, const Footprint& column, float bottom)
{
    addBlock(bridge, column, bottom);
    bridge.footprints.add(column);
}

void addApproachBent(Bridge& bridge,
                     const BentPlan& plan,
                     const ApproachBent& bent,
                     const World::Terrain& terrain)
{
    constexpr auto columnWidth = 1.455f;
    constexpr auto columnLength = 1.74f;
    constexpr auto buried = 0.86f;
    constexpr auto shortestColumn = 0.27f;
    constexpr auto plinthSize = Vec3 {1.636f, 0.95f, 1.932f};
    constexpr auto plinthMiddle = 0.126f;
    constexpr auto longestBraceDrop = 5.75f;
    constexpr auto shortestBraceDrop = 1.78f;
    constexpr auto clearUnderBraces = 4.85f;

    auto station = bent.station;
    auto head = bridge.road.heightAt(station) - headBelowRoad;
    auto isStanding = false;

    for (auto offset: {bent.left, bent.right})
    {
        auto ground = terrain.heightAt(bridge.worldAt(offset, station));
        auto height = head - ground;

        if (height < shortestColumn)
            continue;

        isStanding = true;
        addColumn(bridge,
                  {station, offset, columnLength, columnWidth, head},
                  ground - buried);
        addStone(bridge,
                 station,
                 offset,
                 ground + plinthMiddle,
                 plinthSize,
                 masonryPlinth);

        auto drop = std::min(longestBraceDrop, height - clearUnderBraces);

        if (drop <= shortestBraceDrop)
            continue;

        auto side = offset < 0.f ? -1.f : 1.f;
        addBrace(bridge,
                 station,
                 {offset, head - drop, side * plan.braceReach, head - 0.62f, 0.86f});

        if (plan.hasInnerBraces)
            addBrace(bridge,
                     station,
                     {offset,
                      head - drop + 0.2f,
                      side * bridge.halfWidth * 0.22f,
                      head - 0.53f,
                      0.81f});
    }

    if (isStanding)
        addCap(bridge, station, head, plan.approachCapWidth);
}

void addFarBent(Bridge& bridge, float station)
{
    constexpr auto columnWidth = 1.78f;
    constexpr auto columnLength = 1.86f;
    constexpr auto foot = -3.f;
    constexpr auto braceDrop = 5.6f;

    auto half = bridge.halfWidth;
    auto head = bridge.road.heightAt(station) - headBelowRoad;

    for (auto side: {-1.f, 1.f})
    {
        auto offset = side * half * 0.65f;
        addColumn(bridge, {station, offset, columnLength, columnWidth, head}, foot);

        for (auto reach: {0.92f, 0.3f})
            addBrace(bridge,
                     station,
                     {offset,
                      head - braceDrop,
                      side * half * reach,
                      head - 0.64f,
                      0.95f});
    }

    addCap(bridge, station, head, half * 1.87f);
}
} // namespace

void addStone(Bridge& bridge,
              float station,
              float offset,
              float height,
              const Vec3& size,
              SrgbColour colour)
{
    bridge.add(station,
               {Landmarks::box(bridge.at(offset, height, station), size), colour});
}

void addBents(Bridge& bridge, const BentPlan& plan, const World::Terrain& terrain)
{
    for (auto& bent: plan.approach)
        addApproachBent(bridge, plan, bent, terrain);

    auto start = bridge.ends.farAnchorage;
    auto end = bridge.road.end();
    auto numSpans = (int) std::ceil((end - start) / plan.farSpacing);

    for (auto index = 1; index < numSpans; ++index)
        addFarBent(bridge, std::lerp(start, end, (float) index / (float) numSpans));
}

void addPier(Bridge& bridge,
             float station,
             const PierSize& size,
             const World::Terrain& terrain)
{
    constexpr auto plinthTop = 3.06f;
    constexpr auto plinthWidth = 2.4f;
    constexpr auto plinthLength = 2.65f;

    auto [length, width, top] = size;
    auto groundAt = [&](float place)
    { return terrain.heightAt(bridge.worldAt(0.f, place)); };

    auto lowestGround = std::min(groundAt(station - length * 0.5f),
                                 groundAt(station + length * 0.5f));
    auto block = Footprint {station, 0.f, length, width, top};
    addBlock(bridge, block, underWater);

    if (lowestGround < plinthTop)
    {
        block.length += plinthLength;
        block.width += plinthWidth;
    }

    bridge.footprints.add(block);

    addStone(bridge,
             station,
             0.f,
             top - 0.45f,
             {width + 1.43f, 0.91f, length + 1.8f},
             masonryLip);
    addStone(bridge,
             station,
             0.f,
             1.25f,
             {width + 2.2f, 2.6f, length + 2.4f},
             masonryPlinth);
    addStone(bridge,
             station,
             0.f,
             plinthTop - 0.26f,
             {width + plinthWidth, 0.52f, length + plinthLength},
             masonry);
}

void addAbutments(Bridge& bridge, const World::Terrain& terrain)
{
    constexpr auto length = 9.21f;
    constexpr auto foot = -2.7f;
    constexpr auto belowRoad = 0.3f;

    for (auto station: {bridge.road.start(), bridge.road.end()})
    {
        auto top = bridge.road.heightAt(station) - belowRoad;
        auto footprint =
            Footprint {station, 0.f, length, bridge.halfWidth * 2.04f, top};
        addBlock(bridge, footprint, foot);

        if (terrain.heightAt(bridge.worldAt(0.f, station)) < top)
            bridge.footprints.add(footprint);
    }
}
} // namespace blendiny::Bridges
