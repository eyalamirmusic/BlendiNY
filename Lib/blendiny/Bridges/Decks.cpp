#include "Decks.h"

#include "Lamps.h"
#include "Rails.h"

#include <cmath>
#include <utility>

namespace blendiny::Bridges
{
using Landmarks::Deck;

// Sizes and colours are from districts/bridges.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace
{
constexpr auto asphalt = SrgbColour {0x53, 0x53, 0x54};
constexpr auto kerbStone = SrgbColour {0xbb, 0xb2, 0xa2};
constexpr auto medianSide = SrgbColour {0x51, 0x4f, 0x49};
constexpr auto trackBed = SrgbColour {0x37, 0x38, 0x39};

constexpr auto lowerDeckDepth = 1.39f;
constexpr auto pathLift = 0.12f;

// Something of one width that runs along the whole bridge.
struct Strip
{
    float offset = 0.f;
    float width = 0.f;
    float depth = 0.f;
    SrgbColour top;
    SrgbColour side;
    SrgbColour underside;
};

// `heightAt` gives the height of its top at a station.
template <typename HeightAt>
void addStrip(Bridge& bridge, const Strip& strip, const HeightAt& heightAt)
{
    auto half = strip.width * 0.5f;
    auto stations = bridge.deckStations();

    for (auto& piece: bridge.pieces)
    {
        auto deck = Deck {
            .depth = strip.depth, .top = strip.top, .underside = strip.underside};

        for (auto station: stations)
            if (station >= piece.start && station <= piece.end)
                deck.path.add({bridge.at(strip.offset, heightAt(station), station),
                               -half,
                               half});

        piece.solids.add({std::move(deck), strip.side});
    }
}

void addCrossBeams(Bridge& bridge)
{
    constexpr auto spacing = 13.5f;
    constexpr auto depth = 0.99f;
    constexpr auto thickness = 0.25f;
    constexpr auto inset = 0.13f;

    auto width = 2.f * (bridge.halfWidth - inset);
    auto length = bridge.road.end() - bridge.road.start();
    auto numBeams = (int) (length / spacing);

    for (auto index = 0; index < numBeams; ++index)
    {
        auto station = bridge.road.start() + spacing * ((float) index + 0.5f);
        auto top = bridge.road.heightAt(station) - lowerDeckDepth;

        bridge.add(station,
                   {Landmarks::box(bridge.at(0.f, top - depth * 0.5f, station),
                                   {width, depth, thickness}),
                    bridge.steel.plain});
    }
}
} // namespace

float pathHeightAt(const Bridge& bridge, const DeckPlan& plan, float station)
{
    auto road = plan.pathsAreOnUpperDeck ? bridge.upperRoadAt(station)
                                         : bridge.road.heightAt(station);
    return road + plan.pathRise * bridge.separationAt(station) + pathLift;
}

void addDecks(Bridge& bridge, const DeckPlan& plan)
{
    constexpr auto upperDeckDepth = 0.92f;
    constexpr auto pathDepth = 0.38f;
    constexpr auto kerbWidth = 0.29f;
    constexpr auto kerbHeight = 0.9f;
    constexpr auto medianWidth = 0.6f;
    constexpr auto medianHeight = 0.92f;
    constexpr auto barrierDepth = 0.88f;
    constexpr auto girderSize = 0.53f;
    constexpr auto girderMiddle = -1.36f;
    constexpr auto trackOffset = 2.13f;
    constexpr auto trackWidth = 3.3f;
    constexpr auto trackHeight = 0.055f;

    auto& steel = bridge.steel;

    auto aboveLower = [&](float rise)
    {
        return [&bridge, rise](float station)
        { return bridge.road.heightAt(station) + rise; };
    };

    auto aboveUpper = [&](float rise)
    {
        return [&bridge, rise](float station)
        { return bridge.upperRoadAt(station) + rise; };
    };

    auto path = [&](float station) { return pathHeightAt(bridge, plan, station); };

    addStrip(bridge,
             {.width = bridge.halfWidth * 2.f,
              .depth = lowerDeckDepth,
              .top = asphalt,
              .side = steel.dark,
              .underside = steel.dark},
             aboveLower(0.f));

    if (plan.upperWidth > 0.f)
        addStrip(bridge,
                 {.width = plan.upperWidth,
                  .depth = upperDeckDepth,
                  .top = asphalt,
                  .side = steel.edge,
                  .underside = steel.dark},
                 aboveUpper(0.f));

    if (plan.hasMedian)
        addStrip(bridge,
                 {.width = medianWidth,
                  .depth = barrierDepth,
                  .top = kerbStone,
                  .side = medianSide,
                  .underside = steel.dark},
                 aboveUpper(medianHeight));

    for (auto side: {-1.f, 1.f})
    {
        addStrip(bridge,
                 {.offset = side * plan.pathOffset,
                  .width = plan.pathWidth,
                  .depth = pathDepth,
                  .top = plan.path,
                  .side = plan.pathEdge,
                  .underside = steel.dark},
                 path);

        addStrip(bridge,
                 {.offset = side * plan.kerbOffset,
                  .width = kerbWidth,
                  .depth = barrierDepth,
                  .top = kerbStone,
                  .side = steel.plain,
                  .underside = steel.dark},
                 aboveUpper(kerbHeight));

        addStrip(bridge,
                 {.offset = side * (bridge.halfWidth - 0.15f),
                  .width = girderSize,
                  .depth = girderSize,
                  .top = steel.plain,
                  .side = steel.plain,
                  .underside = steel.plain},
                 aboveLower(girderMiddle + girderSize * 0.5f));

        if (plan.hasTracks)
            addStrip(bridge,
                     {.offset = side * trackOffset,
                      .width = trackWidth,
                      .depth = trackHeight,
                      .top = trackBed,
                      .side = trackBed,
                      .underside = trackBed},
                     aboveLower(trackHeight));
    }

    addCrossBeams(bridge);
    addRails(bridge, plan);
    addLamps(bridge, plan);
}
} //namespace blendiny::Bridges
