#include "BrooklynRamps.h"

#include "Brooklyn.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/brooklynApproach.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto rampAsphalt = SrgbColour {0x60, 0x5f, 0x5e};
constexpr auto rampCycleLane = SrgbColour {0x42, 0x65, 0x5b};
constexpr auto rampConcrete = SrgbColour {0x9e, 0x9b, 0x90};
constexpr auto rampWallCap = SrgbColour {0xcf, 0xc4, 0xae};
constexpr auto rampUnderside = SrgbColour {0x58, 0x53, 0x48};
constexpr auto rampWhiteLine = SrgbColour {0xee, 0xe7, 0xd6};
constexpr auto rampYellowLine = SrgbColour {0xe3, 0xbe, 0x68};
constexpr auto rampColumnTrim = SrgbColour {0x71, 0x6c, 0x62};
constexpr auto rampColumnLip = SrgbColour {0xbe, 0xb2, 0x9c};

constexpr auto rampWallWidth = 0.341f;
constexpr auto rampDeckDepth = 0.8f;

struct RampStrip
{
    // Of the rows, both included.
    int first = 0;
    int last = 0;

    // From the ramp's surface up to the strip's.
    float rise = 0.f;
    float depth = 0.f;

    SrgbColour top;
    SrgbColour side;
};

class RampBuilder
{
public:
    RampBuilder(Bridge& bridgeToUse,
                const BrooklynRamp& rampToUse,
                const World::Terrain& terrainToUse)
        : bridge(bridgeToUse)
        , ramp(rampToUse)
        , terrain(terrainToUse)
    {
        findWhereItLeavesTheStreet();
        findWhereItIsOnColumns();
    }

    void addAll()
    {
        addSurface();
        addWalls();
        addSolidGround();

        for (auto node: ramp.columnNodes)
            addColumn(
                *std::ranges::min_element(rows,
                                          {},
                                          [&](const BrooklynRampRow& row)
                                          { return std::abs(row.node - node); }));
    }

private:
    static constexpr auto edgesOf(const BrooklynRampRow& row)
    {
        return BrooklynEdges {-row.halfWidth, row.halfWidth};
    }

    float riseAt(const BrooklynRampRow& row) const
    {
        return row.height
               - brooklynStreetAt(terrain, bridge.worldAt(row.offset, row.station));
    }

    // Closer to the street the street's own asphalt is the ramp's.
    void findWhereItLeavesTheStreet()
    {
        constexpr auto asGoodAsLevel = 0.04f;
        auto end = ramp.climbs ? 0 : rows.size() - 1;
        auto step = ramp.climbs ? 1 : -1;

        while (riseAt(rows[end + step]) < asGoodAsLevel)
            end += step;

        firstDrawn = ramp.climbs ? end : 0;
        lastDrawn = ramp.climbs ? rows.size() - 1 : end;
    }

    void findWhereItIsOnColumns()
    {
        auto step = ramp.climbs ? -1 : 1;
        abutment = ramp.climbs ? rows.size() - 1 : 0;

        while (riseAt(rows[abutment]) >= brooklynSolidRise)
            abutment += step;
    }

    template <typename EdgesAt>
    void addStrip(const RampStrip& strip, const EdgesAt& edgesAt)
    {
        auto deck = Landmarks::Deck {
            .depth = strip.depth, .top = strip.top, .underside = rampUnderside};
        auto middle = 0.f;

        for (auto index = strip.first; index <= strip.last; ++index)
        {
            auto& row = rows[index];
            auto [left, right] = edgesAt(row);
            middle += row.station / (float) (strip.last - strip.first + 1);
            deck.path.add(
                {bridge.at(row.offset, row.height + strip.rise, row.station),
                 left,
                 right,
                 row.heading});
        }

        if (deck.path.size() > 1)
            bridge.add(middle, {std::move(deck), strip.side});
    }

    void addSurface()
    {
        constexpr auto intoTheGround = 0.5f;

        auto isCycleLane = ramp.kind == BrooklynRampKind::CycleLane;
        auto colour = isCycleLane ? rampCycleLane : rampAsphalt;
        auto firstSolid = ramp.climbs ? firstDrawn : abutment;
        auto lastSolid = ramp.climbs ? abutment : lastDrawn;
        auto edges = [](const BrooklynRampRow& row) { return edgesOf(row); };

        addStrip({firstSolid,
                  lastSolid,
                  0.f,
                  brooklynSolidRise + intoTheGround,
                  colour,
                  rampConcrete},
                 edges);

        addStrip({ramp.climbs ? abutment : 0,
                  ramp.climbs ? rows.size() - 1 : abutment,
                  0.f,
                  rampDeckDepth,
                  colour,
                  rampConcrete},
                 edges);

        if (isCycleLane)
            addLine(0.f, 0.f, rampYellowLine);
        else
            addLine(-1.f, 0.443f, rampYellowLine);

        addLine(1.f, 0.443f, rampWhiteLine);
    }

    // `side` is 1 at the right edge, -1 at the left one and 0 in the middle.
    void addLine(float side, float inset, SrgbColour colour)
    {
        constexpr auto halfWidth = 0.045f;
        constexpr auto aboveSurface = 0.014f;
        constexpr auto depth = 0.05f;

        addStrip({firstDrawn, lastDrawn, aboveSurface, depth, colour, colour},
                 [&](const BrooklynRampRow& row)
                 {
                     auto middle = side * (row.halfWidth - inset);
                     return BrooklynEdges {middle - halfWidth, middle + halfWidth};
                 });
    }

    // Whether there is a wall from this row to the next.
    bool hasWall(int row, float side) const
    {
        // Where the crossing from the plaza comes in.
        constexpr auto openingStart = 10.f;
        constexpr auto openingEnd = 10.6f;

        auto node = rows[row].node;
        auto isInOpening = ramp.kind == BrooklynRampKind::CycleLane && side > 0.f
                           && node >= openingStart && node < openingEnd;

        return !isInOpening && rows[row + 1].node <= ramp.lastWalledNode;
    }

    void addWalls()
    {
        for (auto side: {-1.f, 1.f})
        {
            auto first = 0;

            for (auto row = 0; row < rows.size(); ++row)
            {
                if (row + 1 < rows.size() && hasWall(row, side))
                    continue;

                if (row > first)
                    addWall(side, first, row);

                first = row + 1;
            }
        }
    }

    void addWall(float side, int first, int last)
    {
        constexpr auto up = Vec3 {0.f, 1.f, 0.f};
        constexpr auto foot = -0.3f;
        constexpr auto fromEdge = -0.012f;

        auto isLow = ramp.kind == BrooklynRampKind::CycleLane;
        auto top = isLow ? 0.561f : 0.724f;
        auto capFront = isLow ? -0.043f : -0.038f;
        auto capBack = isLow ? -0.209f : -0.196f;
        auto back = isLow ? -0.246f : -rampWallWidth;
        auto bend = isLow ? 0.011f : 0.251f;

        auto wall = Landmarks::Sweep {.section = {{foot, back},
                                                  {foot, fromEdge},
                                                  {top, capFront},
                                                  {top, capBack, rampWallCap},
                                                  {bend, isLow ? back : -0.231f}}};

        for (auto index = first; index <= last; ++index)
        {
            auto& row = rows[index];
            auto [offset, station] = row.aside(side * row.halfWidth);
            wall.path.add(
                {bridge.at(offset, row.height, station),
                 up,
                 {side * std::cos(row.heading), 0.f, side * std::sin(row.heading)}});
        }

        // The section has to turn the same way round on both sides.
        if (side < 0.f)
            std::ranges::reverse(wall.path);

        bridge.add(rows[(first + last) / 2].station,
                   {std::move(wall), rampConcrete});
    }

    // What nobody can walk or drive through.
    void addSolidGround()
    {
        constexpr auto lowStep = 0.12f;

        for (auto row = 0; row + 1 < rows.size(); ++row)
        {
            if (isOnColumns(row))
                continue;

            if (std::max(riseAt(rows[row]), riseAt(rows[row + 1])) > lowStep)
            {
                addFootprint(row, 0.f, 2.f * rows[row].halfWidth);
                continue;
            }

            for (auto side: {-1.f, 1.f})
                if (hasWall(row, side))
                    addFootprint(row,
                                 side * (rows[row].halfWidth - rampWallWidth * 0.5f),
                                 rampWallWidth);
        }
    }

    bool isOnColumns(int row) const
    {
        return ramp.climbs ? row >= abutment : row < abutment;
    }

    void addFootprint(int row, float aside, float width)
    {
        constexpr auto overlap = 0.1f;

        auto& from = rows[row];
        auto& to = rows[row + 1];
        auto [startOffset, startStation] = from.aside(aside);
        auto [endOffset, endStation] = to.aside(aside);
        auto ahead = endStation - startStation;
        auto across = endOffset - startOffset;

        bridge.footprints.add({(startStation + endStation) * 0.5f,
                               (startOffset + endOffset) * 0.5f,
                               std::hypot(ahead, across) + overlap,
                               width,
                               (from.height + to.height) * 0.5f,
                               std::atan2(across, ahead)});
    }

    struct Block
    {
        float bottom = 0.f;
        float top = 0.f;
        float width = 0.f;
        float length = 0.f;
        SrgbColour colour;
    };

    void addBlock(const BrooklynRampRow& row, const Block& block)
    {
        auto ring = World::Ring {};
        auto footprint = Footprint {row.station,
                                    row.offset,
                                    block.length,
                                    block.width,
                                    block.top,
                                    row.heading};

        for (auto [along, across]: {std::pair {-0.5f, -0.5f},
                                    std::pair {-0.5f, 0.5f},
                                    std::pair {0.5f, 0.5f},
                                    std::pair {0.5f, -0.5f}})
        {
            auto [offset, station] = footprint.placeAt(along, across);
            ring.add({offset, bridge.middle - station});
        }

        bridge.add(row.station,
                   {Landmarks::Frustum {block.bottom, block.top, ring, ring},
                    block.colour});
    }

    void addColumn(const BrooklynRampRow& row)
    {
        constexpr auto width = 1.061f;
        constexpr auto length = 1.316f;
        constexpr auto intoTheGround = 0.6f;

        auto street =
            brooklynStreetAt(terrain, bridge.worldAt(row.offset, row.station));
        auto underside = row.height - rampDeckDepth;
        auto foot = street - intoTheGround;

        addBlock(row, {foot, underside, width, length, rampConcrete});
        addBlock(row, {foot, street + 0.62f, 1.351f, 1.521f, rampColumnTrim});
        addBlock(row,
                 {street + 0.62f, street + 0.78f, 1.392f, 1.554f, rampColumnLip});
        addBlock(row,
                 {underside - 0.42f,
                  underside + 0.05f,
                  row.halfWidth * 1.838f,
                  1.192f,
                  rampColumnTrim});

        bridge.footprints.add(
            {row.station, row.offset, length, width, underside, row.heading});
    }

    Bridge& bridge;
    const BrooklynRamp& ramp;
    const World::Terrain& terrain;
    const eacp::Vector<BrooklynRampRow>& rows = ramp.rows;

    int firstDrawn = 0;
    int lastDrawn = 0;

    // The row where the solid ramp ends and its deck starts.
    int abutment = 0;
};
} // namespace

void addBrooklynRamps(Bridge& bridge, const World::Terrain& terrain)
{
    for (auto& ramp: brooklynRamps(bridge.road))
        RampBuilder {bridge, ramp, terrain}.addAll();
}
} // namespace blendiny::Bridges
