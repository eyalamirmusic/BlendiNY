#include "OneWorldTradeMast.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

// The sizes and colours are from districts/oneworld.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto gunmetal = SrgbColour {0x40, 0x4d, 0x56};
constexpr auto weathered = SrgbColour {0x67, 0x75, 0x82};
constexpr auto flange = SrgbColour {0x84, 0x91, 0x9a};
constexpr auto ringSteel = SrgbColour {0x9b, 0xa5, 0xb0};
constexpr auto darkRingSteel = SrgbColour {0x62, 0x6e, 0x76};
constexpr auto mastNickel = SrgbColour {0xd2, 0xd4, 0xd1};
constexpr auto mastMetal = SrgbColour {0xbd, 0xc3, 0xc7};
constexpr auto broadcastPanel = SrgbColour {0xe7, 0xe0, 0xd4};
constexpr auto beaconLight = SrgbColour {0xff, 0xd0, 0x98};

constexpr auto mastFoot = 416.9664f;
constexpr auto mastTip = 541.3248f;

constexpr auto numLevels = 3;
constexpr auto firstLevel = mastFoot + 1.5f;
constexpr auto levelSpacing = 4.52f;
constexpr auto deckThickness = 0.3f;
constexpr auto postRadius = 20.16f;
constexpr auto numPosts = 18;
constexpr auto numStays = 8;

Slab mastPlate(float width, float bottom, float top, float back, float front)
{
    auto half = width * 0.5f;

    return {.outline = {{-half, bottom}, {half, bottom}, {half, top}, {-half, top}},
            .back = back,
            .front = front};
}

Lathe drum(Lathe::Ring bottom, Lathe::Ring top, int sides)
{
    return {.profile = {bottom, top}, .sides = sides};
}

Lathe hoop(float inner, float outer, float bottom, float top, int sides)
{
    return {.profile = {{bottom, inner},
                        {bottom, outer},
                        {top, outer},
                        {top, inner},
                        {bottom, inner}},
            .sides = sides};
}

constexpr auto onlyNearMast = 0.f;
constexpr auto handrailThickness = 0.16f;

struct Mast
{
    // The bar's ends and its facing are those of the copy that faces downtown.
    void addBars(const ThinBar& bar, int copies)
    {
        for (auto copy = 0; copy < copies; ++copy)
        {
            auto turn = eacp::Maths::radians(360.f * (float) copy / (float) copies);

            auto turned = [&](const Vec3& point)
            {
                auto [x, z] = Frame {{}, turn}.toWorld({point.x, point.z});
                return Vec3 {x, point.y, z};
            };

            auto& added = thinBars.add(bar);
            added.from = turned(bar.from);
            added.to = turned(bar.to);
            added.facing = turned(bar.facing);
        }
    }

    // For bars whose upper end can be seen. The lids are too thin to be seen when the
    // bars disappear.
    void addLiddedBars(ThinBar bar, int copies)
    {
        constexpr auto lidThickness = 0.005f;
        auto along = eacp::Maths::normalize(bar.to - bar.from);

        bar.farThickness = onlyNearMast;
        addBars(bar, copies);
        solids.add({Beam {bar.to - along * lidThickness, bar.to, bar.thickness},
                    bar.colour,
                    copies});
    }

    void addPosts(ThinBar post, float across, float outwards, int copies)
    {
        post.from.x = post.to.x = across;
        post.from.z = post.to.z = outwards;
        post.facing = {0.f, 0.f, 1.f};
        addBars(post, copies);
    }

    // The radius is that of the corners. The bars overlap so far that their outer
    // edges meet there.
    void addHoop(ThinBar side, float radius, float height, int sides)
    {
        auto turn = eacp::Maths::radians(360.f / (float) sides);
        auto thickest = std::max(side.thickness, side.farThickness.value_or(0.f));
        auto overlap = thickest * 0.5f * std::tan(turn * 0.5f);

        auto start = Vec3 {0.f, height, radius};
        auto end = Vec3 {radius * std::sin(turn), height, radius * std::cos(turn)};
        auto along = eacp::Maths::normalize(end - start);

        side.from = start - along * overlap;
        side.to = end + along * overlap;
        addBars(side, sides);
    }

    void addHandrail(float radius, float height, int sides)
    {
        addHoop({.thickness = handrailThickness,
                 .farThickness = onlyNearMast,
                 .colour = mastNickel},
                radius,
                height,
                sides);
    }

    void addLevel(float height)
    {
        constexpr auto sides = 2 * numPosts;

        solids.add(
            {hoop(15.3f, 21.2f, height - deckThickness, height, sides), ringSteel});

        // A joist is higher than it is wide, so it is two bars that overlap.
        for (auto belowTheDeck: {0.34f, 0.48f})
            addLiddedBars({.from = {0.f, height - belowTheDeck, 21.2f},
                           .to = {0.f, height - belowTheDeck, 15.4f},
                           .thickness = 0.27f,
                           .colour = ringSteel},
                          numPosts);

        addHoop({.thickness = 0.78f, .farThickness = 1.23f, .colour = weathered},
                21.095f,
                height - 0.19f,
                sides);

        constexpr auto railHeight = 0.94f;
        constexpr auto halfPair = 0.85f;
        addHandrail(21.38f, height + railHeight, sides);

        for (auto across: {-halfPair, halfPair})
            addPosts({.from = {0.f, height - 0.14f, 0.f},
                      .to = {0.f, height + railHeight, 0.f},
                      .thickness = 0.07f,
                      .farThickness = onlyNearMast,
                      .colour = mastNickel},
                     across,
                     21.35f,
                     numPosts);
    }

    // Two bars, one behind the other, up to the top deck. What stands above it is
    // solid, since a bar is open at its end.
    void addRingPosts(const ThinBar& front, float top, float back, float outside)
    {
        constexpr auto topDeck = firstLevel + levelSpacing * (float) (numLevels - 1);
        constexpr auto inTheDeck = topDeck - deckThickness * 0.5f;

        auto post = front;
        auto half = front.thickness * 0.5f;
        post.from = {0.f, mastFoot, 0.f};
        post.to = {0.f, inTheDeck, 0.f};
        addPosts(post, 0.f, outside - half, numPosts);

        post.farThickness = onlyNearMast;
        addPosts(post, 0.f, back + half, numPosts);

        solids.add({mastPlate(front.thickness, inTheDeck, top, back, outside),
                    front.colour,
                    numPosts});
    }

    void addBraces(float height)
    {
        constexpr auto turn = eacp::Maths::radians(360.f / (float) numPosts);
        auto nextX = postRadius * std::sin(turn);
        auto nextZ = postRadius * std::cos(turn);
        auto top = height + levelSpacing;

        addBars({.from = {0.f, height, postRadius},
                 .to = {nextX, top, nextZ},
                 .thickness = 0.264f,
                 .farThickness = 0.56f,
                 .colour = gunmetal},
                numPosts);
        addBars({.from = {0.f, top, postRadius},
                 .to = {nextX, height, nextZ},
                 .thickness = 0.156f,
                 .farThickness = onlyNearMast,
                 .colour = weathered},
                numPosts);
    }

    void addRing()
    {
        addRingPosts({.thickness = 0.34f, .farThickness = 0.69f, .colour = flange},
                     427.866f,
                     19.87f,
                     20.45f);
        addRingPosts({.thickness = 0.35f,
                      .farThickness = onlyNearMast,
                      .colour = darkRingSteel},
                     427.786f,
                     15.285f,
                     15.915f);

        for (auto level = 0; level < numLevels; ++level)
            addLevel(firstLevel + levelSpacing * (float) level);

        for (auto level = 0; level + 1 < numLevels; ++level)
            addBraces(firstLevel + levelSpacing * (float) level);

        addPanels();

        solids.add({mastPlate(1.67f, 418.94f, 420.39f, 3.f, 17.f),
                    darkRingSteel,
                    numStays});
        addLiddedBars({.from = {0.f, mastFoot, 5.45f},
                       .to = {0.f, 422.666f, 15.2f},
                       .thickness = 0.54f,
                       .colour = ringSteel},
                      numStays);
    }

    // Side by side, the bars of a panel look like one plate.
    void addPanels()
    {
        constexpr auto numPanels = 6;
        constexpr auto barsPerPanel = 4;
        constexpr auto barWidth = 1.24f / (float) barsPerPanel;
        constexpr auto outwards = 19.54f;

        for (auto bar = 0; bar < barsPerPanel; ++bar)
        {
            auto across =
                ((float) bar - (float) (barsPerPanel - 1) * 0.5f) * barWidth;

            addLiddedBars({.from = {across, 418.44f, outwards},
                           .to = {across, 424.49f, outwards},
                           .thickness = barWidth,
                           .colour = broadcastPanel,
                           .facing = {0.f, 0.f, 1.f}},
                          numPanels);
        }
    }

    void addCollar(float height, float radius, float mastRadius)
    {
        constexpr auto numStruts = 10;
        constexpr auto sides = 2 * numStruts;
        constexpr auto railHeight = 1.36f;

        solids.add({drum({height - 0.74f, radius}, {height, radius}, sides),
                    darkRingSteel});
        solids.add(
            {drum({height, radius + 0.15f}, {height + 0.4f, radius + 0.15f}, sides),
             flange});
        addHandrail(radius, height + railHeight, sides);
        addPosts({.from = {0.f, height + 0.3f, 0.f},
                  .to = {0.f, height + railHeight, 0.f},
                  .thickness = 0.07f,
                  .farThickness = onlyNearMast,
                  .colour = ringSteel},
                 0.f,
                 radius,
                 numStruts);

        constexpr auto insideTheMast = 0.2f;
        auto foot = Vec3 {0.f, height - 2.9f, mastRadius};
        auto top = Vec3 {0.f, height - 0.62f, radius - 0.18f};
        auto along = eacp::Maths::normalize(top - foot);

        addBars({.from = foot - along * insideTheMast,
                 .to = top,
                 .thickness = 0.186f,
                 .farThickness = onlyNearMast,
                 .colour = darkRingSteel},
                numStruts);
    }

    void addAntenna()
    {
        constexpr auto sides = 16;
        constexpr auto numConduits = 6;
        constexpr auto beaconHeight = 1.18f;

        constexpr auto joints = std::array {Lathe::Ring {mastFoot, 2.135f},
                                            Lathe::Ring {452.f, 1.74f},
                                            Lathe::Ring {467.8f, 1.47f},
                                            Lathe::Ring {482.6f, 1.37f},
                                            Lathe::Ring {497.4f, 1.24f},
                                            Lathe::Ring {512.1f, 1.1f},
                                            Lathe::Ring {526.6f, 0.71f},
                                            Lathe::Ring {mastTip, 0.13f}};
        constexpr auto collarRadii =
            std::array {5.28f, 3.71f, 3.43f, 3.15f, 2.87f, 2.59f};

        for (auto index = std::size_t {1}; index < joints.size(); ++index)
        {
            auto& low = joints[index - 1];
            auto& high = joints[index];
            auto isLast = index + 1 == joints.size();
            auto thickness = index <= 2 ? 0.3f : 0.154f;
            auto farThickness = isLast ? thickness : 0.44f;
            auto belowTheJoint = isLast ? 0.65f : 0.f;

            solids.add({drum(low, high, sides), mastMetal});
            addBars({.from = {0.f, low.height, low.radius},
                     .to = {0.f, high.height - belowTheJoint, high.radius},
                     .thickness = thickness,
                     .farThickness = farThickness,
                     .colour = mastNickel,
                     .facing = {0.f, 0.f, 1.f}},
                    numConduits);
        }

        for (auto index = std::size_t {0}; index < collarRadii.size(); ++index)
        {
            auto& joint = joints[index + 1];
            addCollar(joint.height, collarRadii[index], joint.radius);
        }

        solids.add({drum({mastTip - beaconHeight, 0.54f}, {mastTip, 0.46f}, sides),
                    beaconLight});
    }

    void addStays()
    {
        constexpr auto socketEnd = 0.095f;

        // Of each pair only one is left far away, as thick as both.
        for (auto [side, farThickness]:
             {std::pair {-1.f, 0.5f}, std::pair {1.f, onlyNearMast}})
        {
            auto low = Vec3 {side * 0.44f, 427.3f, 17.916f};
            auto high = Vec3 {side * 0.27f, 451.43f, 3.83f};

            addBars({.from = low,
                     .to = high,
                     .thickness = 0.2f,
                     .farThickness = farThickness,
                     .colour = gunmetal},
                    numStays);
            addLiddedBars({.from = low,
                           .to = low + (high - low) * socketEnd,
                           .thickness = 0.44f,
                           .colour = mastNickel},
                          numStays);
        }
    }

    eacp::Vector<Solid> solids;
    eacp::Vector<ThinBar> thinBars;
};
} // namespace

MastParts oneWorldTradeMast()
{
    auto mast = Mast {};
    mast.addRing();
    mast.addAntenna();
    mast.addStays();

    return {std::move(mast.solids), std::move(mast.thinBars)};
}
} // namespace blendiny::Landmarks
