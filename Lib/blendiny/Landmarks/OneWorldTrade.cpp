#include "LandmarkEntries.h"
#include "OneWorldTradeMast.h"
#include "SteppedTier.h"

#include <eacp/Core/Maths/Constants.h>

#include <array>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks
{
namespace
{
using Shapes::Frontage;
using Shapes::SrgbColour;

// The sizes and colours are from districts/oneworld.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto glassFinsOverSteel = SrgbColour {0xa0, 0xb4, 0xc8};
constexpr auto finJoint = SrgbColour {0x57, 0x60, 0x67};
constexpr auto doorGlass = SrgbColour {0x66, 0x7c, 0x87};
constexpr auto paleSteel = SrgbColour {0xd2, 0xd4, 0xd1};
constexpr auto flashingMetal = SrgbColour {0x9a, 0xa7, 0xb0};
constexpr auto roofDeck = SrgbColour {0x47, 0x48, 0x4b};

constexpr auto halfWidth = 31.f;
constexpr auto baseTop = 56.6928f;
constexpr auto shaftTop = 416.9664f;

// Of the square roof, which is turned by 45 degrees.
constexpr auto roofCorner = 32.329f;

constexpr auto baseStoreys = 14;
constexpr auto shaftStoreys = 89;

constexpr auto numSides = 4;

World::Ring turnedSquare(float corner)
{
    return {{0.f, corner}, {corner, 0.f}, {0.f, -corner}, {-corner, 0.f}};
}

Tier squareTier()
{
    return steppedTier({}, {{halfWidth, halfWidth, ""}}, "");
}

Tier inMetal(Tier tier, SrgbColour walls, SrgbColour roof)
{
    constexpr auto olderOffice = 4;
    constexpr auto plainTint = 17;

    tier.look.type = olderOffice;
    tier.look.tint = plainTint;
    tier.wallColour = walls;
    tier.roofColour = roof;
    tier.faces.clear();

    for (auto edge = 0; edge < tier.outline.size(); ++edge)
        tier.faces.add({.frontage = Frontage::partyWall});

    return tier;
}

Tier base()
{
    auto tier = inMetal(squareTier(), glassFinsOverSteel, paleSteel);
    tier.top = baseTop;
    tier.storeys = baseStoreys;
    tier.groundStoreyHeight = baseTop / (float) baseStoreys;

    return tier;
}

Tier shaft()
{
    constexpr auto curtainWall = 7;
    constexpr auto itsOwnGlass = 8;

    auto tier = squareTier();
    tier.bottom = baseTop;
    tier.top = shaftTop;
    tier.storeys = shaftStoreys;
    tier.firstStorey = baseStoreys;
    tier.topOutline = turnedSquare(roofCorner);
    tier.look.type = curtainWall;
    tier.look.finish = itsOwnGlass;
    tier.roofColour = paleSteel;
    tier.faces.clear();

    for (auto triangle = 0; triangle < 2 * numSides; ++triangle)
        tier.faces.add(Face {});

    return tier;
}

// Stands a little out of the glass all round.
Tier flashing(float bottom, float top)
{
    constexpr auto outOfTheGlass = 1.004f;

    auto lower = squareTier().outline;
    auto upper = turnedSquare(roofCorner);
    auto risen = (bottom - baseTop) / (shaftTop - baseTop);

    auto tier = Tier {.bottom = bottom, .top = top};

    auto addPoint = [&](World::PointXZ from, World::PointXZ to)
    {
        tier.outline.add({(from.x + (to.x - from.x) * risen) * outOfTheGlass,
                          (from.z + (to.z - from.z) * risen) * outOfTheGlass});
    };

    for (auto side = 0; side < numSides; ++side)
    {
        addPoint(lower[side], upper[side]);
        addPoint(lower[(side + 1) % numSides], upper[side]);
    }

    return inMetal(std::move(tier), flashingMetal, flashingMetal);
}

Tier deck()
{
    constexpr auto rimWidth = 0.36f;
    constexpr auto thickness = 0.12f;
    constexpr auto rimAtCorner = rimWidth * std::numbers::sqrt2_v<float>;

    auto tier = Tier {.bottom = shaftTop, .top = shaftTop + thickness};
    tier.outline = turnedSquare(roofCorner - rimAtCorner);

    return inMetal(std::move(tier), roofDeck, roofDeck);
}

Slab panel(float width, float bottom, float top, float outOfTheWall)
{
    constexpr auto depthInTheWall = 0.1f;
    auto half = width * 0.5f;

    return {.outline = {{-half, bottom}, {half, bottom}, {half, top}, {-half, top}},
            .back = halfWidth - depthInTheWall,
            .front = halfWidth + outOfTheWall};
}

void addJoints(eacp::Vector<Solid>& solids)
{
    constexpr auto thickness = 0.24f;
    constexpr auto outOfTheWall = 0.04f;

    for (auto joint = 1; joint < baseStoreys; ++joint)
    {
        auto height = baseTop * (float) joint / (float) baseStoreys;

        solids.add({panel(2.f * halfWidth,
                          height - thickness * 0.5f,
                          height + thickness * 0.5f,
                          outOfTheWall),
                    finJoint,
                    numSides});
    }
}

void addDoors(eacp::Vector<Solid>& solids)
{
    struct Door
    {
        float width;
        float height;
    };

    constexpr auto outOfTheWall = 0.08f;

    // South, east, north and west.
    constexpr auto doors = std::array {Door {21.03f, 19.2f},
                                       Door {8.84f, 19.2f},
                                       Door {14.94f, 20.73f},
                                       Door {8.84f, 19.2f}};
    auto turn = 0.f;

    for (auto [width, height]: doors)
    {
        solids.add({.shape = panel(width, 0.f, height, outOfTheWall),
                    .colour = doorGlass,
                    .firstTurn = turn});
        turn += eacp::Maths::radians(90.f);
    }
}

void addLeaningEdges(eacp::Vector<Solid>& solids)
{
    constexpr auto thickness = 0.65f;
    constexpr auto corner = eacp::Maths::Vec3 {halfWidth, baseTop, halfWidth};

    for (auto roofPoint: {eacp::Maths::Vec3 {roofCorner, shaftTop, 0.f},
                          eacp::Maths::Vec3 {0.f, shaftTop, roofCorner}})
        solids.add({Beam {corner, roofPoint, thickness}, paleSteel, numSides});
}

MastParts trimAndMast()
{
    auto parts = oneWorldTradeMast();
    addJoints(parts.solids);
    addDoors(parts.solids);
    addLeaningEdges(parts.solids);

    return parts;
}
} // namespace

Landmark oneWorldTrade()
{
    auto [solids, thinBars] = trimAndMast();

    return {.name = "One World Trade Center",
            .bins = {1088469},
            .frame = {{-265.688f, 1439.537f}, 0.05926f},
            .tiers = {base(),
                      shaft(),
                      flashing(344.16f, 345.62f),
                      flashing(377.19f, 378.65f),
                      flashing(394.07f, 395.5f),
                      flashing(414.38f, 417.01f),
                      deck()},
            .solids = std::move(solids),
            .thinBars = std::move(thinBars)};
}
} // namespace blendiny::Landmarks
