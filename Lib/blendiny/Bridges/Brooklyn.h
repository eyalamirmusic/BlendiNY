#pragma once

#include "Bridge.h"

#include <blendiny/World/Terrain.h>

#include <eacp/Core/Maths/Constants.h>

namespace blendiny::Bridges
{
constexpr auto brooklynEnds =
    Bridge::Ends {514.936f, 798.4f, 1284.7084f, 1568.1724f};

// The road is on its own thin deck before this station.
constexpr auto brooklynMainRoadStart = 180.f;

struct BrooklynEdges
{
    float left = 0.f;
    float right = 0.f;
};

// Offsets of the roadway's two sides.
BrooklynEdges brooklynRoadEdgesAt(float station);

// From the road down to the underside of its deck.
float brooklynRoadDepthAt(float station);

// The walk down the middle, above the road. It starts before the road does.
float brooklynPromenadeAt(const Bridge& bridge, float station);
float brooklynPromenadeHalfWidthAt(float station);

constexpr auto brooklynPromenadeStart = 9.f;

// Between any two of them its sides and its floor are straight.
eacp::Vector<float>
    brooklynPromenadeStations(const Bridge& bridge, float from, float to);

float brooklynDistanceToTower(float station);

constexpr auto brooklynBronze = SrgbColour {0x8c, 0x6b, 0x59};

// All of these need a bridge that is cut into pieces already.
void addBrooklynRoadway(Bridge& bridge);
void addBrooklynPromenade(Bridge& bridge);
void addBrooklynTrusses(Bridge& bridge);
void addBrooklynCables(Bridge& bridge);
void addBrooklynStays(Bridge& bridge);
void addBrooklynRails(Bridge& bridge);
void addBrooklynLamps(Bridge& bridge);
void addBrooklynSupports(Bridge& bridge, const World::Terrain& terrain);
void addBrooklynTowers(Bridge& bridge);

struct BrooklynBlock
{
    float from = 0.f;
    float to = 0.f;
    BrooklynEdges sides;
    SrgbColour colour;
};

// Its top and bottom are straight from one end to the other, and may slope.
template <typename TopAt, typename BottomAt>
void addBrooklynBlock(Bridge& bridge,
                      const BrooklynBlock& block,
                      const TopAt& topAt,
                      const BottomAt& bottomAt)
{
    auto [from, to, sides, colour] = block;
    auto start = from - bridge.middle;
    auto end = to - bridge.middle;

    auto slab = Landmarks::Slab {.outline = {{start, bottomAt(from)},
                                             {end, bottomAt(to)},
                                             {end, topAt(to)},
                                             {start, topAt(from)}},
                                 .back = sides.left,
                                 .front = sides.right};

    bridge.add((from + to) * 0.5f,
               {.shape = std::move(slab),
                .colour = colour,
                .firstTurn = eacp::Maths::radians(90.f)});
}
} // namespace blendiny::Bridges
