#include "GrandCentral.h"

#include "TierStack.h"

#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks::GrandCentral
{
namespace
{
// The sizes and colours are from districts/central.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
using eacp::Maths::Vec3;

constexpr auto roadColour = Shapes::SrgbColour {0x4a, 0x49, 0x46};
constexpr auto laneYellow = Shapes::SrgbColour {0xd6, 0x9a, 0x35};
constexpr auto girderSteel = Shapes::SrgbColour {0x87, 0x86, 0x79};
constexpr auto edgeSteel = Shapes::SrgbColour {0x72, 0x73, 0x6b};

constexpr auto viaductMiddle = 0.37f;
constexpr auto viaductWidth = 10.143f;
constexpr auto viaductTop = 6.03f;
constexpr auto viaductDepth = 0.42f;

// Of the road on the terrace, which the viaduct's meets.
constexpr auto terraceRoadFront = 56.47f;

// Over 42nd Street, and over 41st Street at the other end of the café.
constexpr auto firstSpanEnd = 93.25f;
constexpr auto secondSpanStart = 149.29f;

// The ramp ends level with the higher side of Park Avenue.
constexpr auto rampStart = 170.83f;
constexpr auto rampEnd = 228.83f;
constexpr auto rampEndTop = 2.4f;

constexpr auto quarterOfATurn = std::numbers::pi_v<float> * 0.5f;

struct Span
{
    float length() const { return end - start; }
    float middle() const { return (start + end) * 0.5f; }

    float start = 0.f;
    float end = 0.f;
};

// Of the whole road from the ramp's foot to the terrace, on both sides of a line
// beside its middle.
Deck roadStrip(float offset, float width, float lift, float depth)
{
    auto strip = Deck {.path = {}, .depth = depth};
    auto across = viaductMiddle + offset;

    for (auto [height, z]: {std::pair {rampEndTop, rampEnd},
                            std::pair {viaductTop, rampStart},
                            std::pair {viaductTop, terraceRoadFront}})
        strip.path.add({{across, height + lift, z}, -width * 0.5f, width * 0.5f});

    return strip;
}

void addRoad(eacp::Vector<Solid>& solids)
{
    constexpr auto terraceRoadDepth = 9.41f;
    constexpr auto terraceRoadMiddle = terraceRoadFront - terraceRoadDepth * 0.5f;
    constexpr auto lineLift = 0.02f;
    constexpr auto lineWidth = 0.1f;

    auto road = roadStrip(0.f, viaductWidth, 0.f, viaductDepth);
    road.top = roadColour;
    road.underside = iron;
    solids.add({.shape = std::move(road), .colour = zinc});

    solids.add(Towers::blockBetween({0.f, terraceRoadMiddle},
                                    85.87f,
                                    terraceRoadDepth,
                                    terraceTop - 0.1f,
                                    viaductTop,
                                    roadColour));

    for (auto side: {-1.f, 1.f})
    {
        solids.add({.shape = roadStrip(side * 0.112f, lineWidth, lineLift, 0.04f),
                    .colour = laneYellow});
        solids.add(Towers::blockBetween({side * 22.4f, terraceRoadMiddle},
                                        40.51f,
                                        lineWidth,
                                        viaductTop - lineLift,
                                        viaductTop + lineLift,
                                        laneYellow));
    }
}

// Steel arches from one support to the next, with beams across below the road.
void addSpan(Landmark& landmark, const Span& span)
{
    constexpr auto numSteps = 24;
    constexpr auto springing = 3.287f;
    constexpr auto rise = 1.639f;
    constexpr auto outerGirder = 4.99f;

    auto half = span.length() * 0.5f;
    auto arch =
        Arch {.halfWidth = half - 0.1f, .top = springing + rise, .rise = rise};

    // Lower than the girders, so that the two undersides do not share a place.
    auto flange = arch;
    flange.top -= 0.07f;

    auto archwayBetween = [&](float back, float front, float top)
    {
        auto wall = Archway {.left = -half,
                             .right = half,
                             .foot = springing,
                             .top = top,
                             .curve = {},
                             .back = back,
                             .front = front};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto share = 2.f * (float) step / (float) numSteps - 1.f;
            wall.curve.add(arch.at(share * quarterOfATurn));
        }

        return wall;
    };

    auto placeAt = [&](float across, float turn) -> Frame
    { return {{viaductMiddle + across, span.middle()}, turn}; };

    auto girders = SolidGroup {.places = {placeAt(outerGirder, quarterOfATurn),
                                          placeAt(-outerGirder, -quarterOfATurn)},
                               .solids = {}};
    girders.solids.add(
        {.shape = archwayBetween(-0.22f, 0.15f, 5.812f), .colour = girderSteel});
    girders.solids.add(
        {.shape = mouldingAround(
             flange,
             {.width = 0.077f, .back = -0.223f, .front = 0.303f, .steps = 40}),
         .colour = edgeSteel});
    landmark.solidGroups.add(std::move(girders));

    auto ribs = SolidGroup {};

    for (auto across: {-3.234f, -1.078f, 1.078f, 3.234f})
        ribs.places.add(placeAt(across, quarterOfATurn));

    ribs.solids.add(
        {.shape = archwayBetween(-0.053f, 0.053f, 5.63f), .colour = iron});
    landmark.solidGroups.add(std::move(ribs));

    auto beams = SolidGroup {.places = {placeAt(0.f, 0.f)}, .solids = {}};
    auto numBeams = (int) std::round(span.length() / 3.1f);

    for (auto beam = 0; beam < numBeams; ++beam)
    {
        auto z = span.length() * (((float) beam + 0.5f) / (float) numBeams - 0.5f);
        beams.solids.add(
            {.shape = box({0.f, arch.heightAt(z) + 0.29f, z}, {9.74f, 0.21f, 0.12f}),
             .colour = iron});
    }

    landmark.solidGroups.add(std::move(beams));
}

// Two piers on each side of 41st Street, and two in front of the café.
void addPiers(Landmark& landmark)
{
    constexpr auto footWidth = 1.38f;
    constexpr auto footDepth = 1.54f;

    auto piers = SolidGroup {};
    piers.solids = {
        Towers::blockBetween({}, footWidth, footDepth, -1.27f, 1.17f, granite),
        Towers::blockBetween({}, 1.07f, 1.21f, 1.f, 5.7f, stone),
        Towers::blockBetween({}, 1.57f, 1.62f, 4.52f, 5.14f, granite)};

    for (auto z: {93.56f, 148.72f, 171.12f})
        for (auto side: {-1.f, 1.f})
        {
            auto middle = World::PointXZ {viaductMiddle + side * 4.63f, z};
            piers.places.add({middle});
            landmark.streetWalls.add(
                Towers::centredBlock(middle, footWidth, footDepth));
        }

    landmark.solidGroups.add(std::move(piers));
}

// The café stays as the city's data has it, on the asphalt of Park Avenue. It gets
// walls up to the road, and its surveyed outline stops cars.
void addCafe(Landmark& landmark, eacp::Vector<Solid>& solids)
{
    landmark.streetWalls.add({{-4.687f, 149.23f},
                              {5.421f, 149.254f},
                              {5.58f, 93.143f},
                              {-4.528f, 93.109f}});

    constexpr auto insideItsWalls = 0.15f;
    constexpr auto start = firstSpanEnd + insideItsWalls;
    constexpr auto end = secondSpanStart - insideItsWalls;

    solids.add(Towers::blockBetween({viaductMiddle, (start + end) * 0.5f},
                                    9.4f,
                                    end - start,
                                    0.f,
                                    viaductTop - 0.3f,
                                    stone));
}

// Walls on both sides of the ramp, filled between them.
void addRampWalls(Landmark& landmark)
{
    constexpr auto width = 9.86f;
    constexpr auto insideTheRoad = 0.3f;

    // The ramp is level with the ground nearby from here on.
    constexpr auto lowEnd = rampEnd - 2.f;

    auto wall = Slab {.outline = {{-rampEnd, 1.f},
                                  {-rampStart, -1.2f},
                                  {-rampStart, viaductTop - insideTheRoad},
                                  {-rampEnd, rampEndTop - insideTheRoad}},
                      .back = -width * 0.5f,
                      .front = width * 0.5f};

    landmark.solidGroups.add(
        {.places = {{{viaductMiddle, 0.f}, quarterOfATurn}},
         .solids = {{.shape = std::move(wall), .colour = stone}}});
    landmark.streetWalls.add(
        Towers::centredBlock({viaductMiddle, (rampStart + lowEnd) * 0.5f},
                             viaductWidth,
                             lowEnd - rampStart));
}

struct Railings
{
    // Along a straight edge of the road, between two points at its height.
    void addSteel(const Vec3& from, const Vec3& to)
    {
        constexpr auto postSpacing = 3.3f;
        constexpr auto barSpacing = 0.5f;
        constexpr auto topRail = 1.04f;
        constexpr auto footRail = 0.2f;
        constexpr auto thickness = 0.1f;

        auto along = to - from;
        auto length = eacp::Maths::length(along);

        for (auto height: {footRail, topRail})
            bars.add({.from = above(from, height),
                      .to = above(to, height),
                      .thickness = thickness,
                      .farThickness = {},
                      .colour = zinc});

        auto numPosts = (int) std::ceil(length / postSpacing);

        for (auto post = 0; post <= numPosts; ++post)
        {
            auto foot = from + along * ((float) post / (float) numPosts);
            bars.add({.from = above(foot, -0.1f),
                      .to = above(foot, topRail + 0.07f),
                      .thickness = 0.13f,
                      .farThickness = {},
                      .colour = iron});
        }

        auto numBars = (int) std::ceil(length / barSpacing);

        for (auto bar = 1; bar < numBars; ++bar)
        {
            auto foot = from + along * ((float) bar / (float) numBars);
            bars.add({.from = above(foot, footRail),
                      .to = above(foot, topRail),
                      .thickness = 0.04f,
                      .farThickness = 0.f,
                      .colour = zinc});
        }
    }

    // Of stone, along the front of one wing of the terrace.
    void addStone(float left, float right)
    {
        constexpr auto numBays = 10;
        constexpr auto shaftsPerBay = 7;
        constexpr auto z = 57.03f;
        auto width = right - left;
        auto middle = World::PointXZ {(left + right) * 0.5f, z};

        solids.add(
            Towers::blockBetween(middle, width, 0.45f, 5.95f, 6.33f, granite));
        solids.add(Towers::blockBetween(middle, width, 0.49f, 7.03f, 7.2f, pale));

        for (auto pier = 0; pier <= numBays; ++pier)
        {
            constexpr auto pierWidth = 0.519f;
            auto x = left + pierWidth * 0.5f
                     + (width - pierWidth) * (float) pier / (float) numBays;
            solids.add(Towers::blockBetween(
                {x, z}, pierWidth - 0.02f, 0.47f, 6.2f, 7.1f, stone));

            if (pier == numBays)
                break;

            for (auto shaft = 1; shaft <= shaftsPerBay; ++shaft)
            {
                auto share = (float) shaft / (float) (shaftsPerBay + 1);
                auto across = x + share * (width - pierWidth) / (float) numBays;
                bars.add({.from = {across, 6.25f, z},
                          .to = {across, 7.1f, z},
                          .thickness = 0.17f,
                          .farThickness = {},
                          .colour = stone,
                          .isRound = true});
            }
        }
    }

    static Vec3 above(const Vec3& point, float height)
    {
        return point + Vec3 {0.f, height, 0.f};
    }

    eacp::Vector<Solid>& solids;
    eacp::Vector<ThinBar>& bars;
};

void addRailings(eacp::Vector<Solid>& solids, eacp::Vector<ThinBar>& bars)
{
    constexpr auto fromMiddle = 4.96f;
    constexpr auto stoneStart = 10.f;
    constexpr auto stoneEnd = 42.985f;
    constexpr auto sideRailing = 42.85f;
    constexpr auto front = 57.1f;

    auto railings = Railings {.solids = solids, .bars = bars};
    railings.addStone(-stoneEnd, -stoneStart);
    railings.addStone(stoneStart, stoneEnd);

    for (auto side: {-1.f, 1.f})
    {
        auto x = viaductMiddle + side * fromMiddle;
        railings.addSteel({x, viaductTop, front}, {x, viaductTop, rampStart});
        railings.addSteel({x, viaductTop, rampStart}, {x, rampEndTop, rampEnd});
        railings.addSteel({x, terraceTop, front},
                          {side * stoneStart, terraceTop, front});
        railings.addSteel({side * sideRailing, terraceTop, 42.4f},
                          {side * sideRailing, terraceTop, front - 0.2f});
    }
}
} // namespace

void addViaduct(Landmark& landmark)
{
    auto whole = SolidGroup {.places = {{}}, .solids = {}};
    addRoad(whole.solids);
    addCafe(landmark, whole.solids);
    addRailings(whole.solids, landmark.thinBars);
    landmark.solidGroups.add(std::move(whole));

    addSpan(landmark, {.start = terraceFront, .end = firstSpanEnd});
    addSpan(landmark, {.start = secondSpanStart, .end = rampStart});
    addPiers(landmark);
    addRampWalls(landmark);
}
} // namespace blendiny::Landmarks::GrandCentral
