#include "FlatironOrnament.h"
#include "LandmarkEntries.h"

#include <array>
#include <cmath>
#include <utility>

namespace blendiny::Landmarks
{
namespace
{
using Shapes::Frontage;
using Shapes::SrgbColour;

// The plan, heights and colours are from districts/flatiron.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto stone = SrgbColour {0xd1, 0xc2, 0xac};
constexpr auto ornament = SrgbColour {0xe9, 0xda, 0xc1};
constexpr auto shopBronze = SrgbColour {0x36, 0x2e, 0x2a};
constexpr auto roofing = SrgbColour {0x77, 0x70, 0x67};
constexpr auto atticRoofing = SrgbColour {0xac, 0xaa, 0xa3};
constexpr auto liftHouseBrick = SrgbColour {0x9c, 0x90, 0x85};
constexpr auto liftHouseRoofing = SrgbColour {0x73, 0x6d, 0x65};

// Of BuildingLook::type.
constexpr auto loft = 3;
constexpr auto olderOffice = 4;

constexpr auto storeyHeights =
    std::array {0.f,    5.57f,  10.38f, 14.94f, 19.33f, 23.10f, 26.87f, 30.64f,
                34.41f, 38.18f, 41.95f, 45.72f, 49.49f, 53.26f, 57.03f, 60.80f,
                64.87f, 69.26f, 73.62f, 78.22f, 82.51f, 86.87f};

constexpr auto firstArcadeStorey = 17;
constexpr auto atticStorey = 20;
constexpr auto atticTop = storeyHeights.back();

constexpr auto baysOnTwentySecondStreet = 4;
constexpr auto baysOnAvenue = 9;

float heightOfStorey(int storey)
{
    return storeyHeights[(std::size_t) storey];
}

const RoundedPlan& mainPlan()
{
    static const auto plan = RoundedPlan {{{{-11.22f, 27.68f}, 3.19f},
                                           {{11.22f, 27.78f}, 3.19f},
                                           {{-10.59f, -20.66f}, 3.75f}}};
    return plan;
}

Tier tierOf(World::Ring outline, SrgbColour wallColour, SrgbColour roofColour)
{
    constexpr auto limestoneTint = 17;

    auto tier = Tier {};
    tier.faces = eacp::Vector<Face>(outline.size());
    tier.outline = std::move(outline);
    tier.look.type = olderOffice;
    tier.look.tint = limestoneTint;
    tier.wallColour = wallColour;
    tier.roofColour = roofColour;

    return tier;
}

void setFrontages(Tier& tier, Frontage frontage)
{
    for (auto& face: tier.faces)
        face.frontage = frontage;
}

void setStoreys(Tier& tier, int firstStorey, int endStorey)
{
    tier.bottom = heightOfStorey(firstStorey);
    tier.top = heightOfStorey(endStorey);
    tier.storeys = endStorey - firstStorey;
    tier.firstStorey = firstStorey;
}

// One edge per bay, which the wall shader fills with two windows, and a window
// in each of the three edges in the middle of the prow.
Tier mainTier(int firstStorey, int endStorey)
{
    constexpr auto southEastEdges = 4;
    constexpr auto prowEdges = 5;
    constexpr auto prowStart =
        baysOnTwentySecondStreet + southEastEdges + baysOnAvenue;

    auto outline = mainPlan().outline({{baysOnTwentySecondStreet, southEastEdges},
                                       {baysOnAvenue, prowEdges},
                                       {baysOnAvenue, 3}});
    auto tier = tierOf(std::move(outline), stone, roofing);
    setStoreys(tier, firstStorey, endStorey);

    for (auto edge: {prowStart, prowStart + prowEdges - 1})
        tier.faces[edge].frontage = Frontage::partyWall;

    return tier;
}

Tier flatironBase()
{
    auto tier = mainTier(0, 2);
    tier.groundStoreyHeight = heightOfStorey(1);
    tier.look.type = loft;
    setFrontages(tier, Frontage::street);

    return tier;
}

// Narrow enough for one wide window, with a blank pier on both sides.
constexpr auto archedWallWidth = 4.2f;

World::PointXZ pointBetween(World::PointXZ from, World::PointXZ to, float share)
{
    return {std::lerp(from.x, to.x, share), std::lerp(from.z, to.z, share)};
}

Tier arcade()
{
    auto tier = mainTier(firstArcadeStorey, firstArcadeStorey + 2);
    tier.look.type = loft;

    auto outline = std::exchange(tier.outline, {});
    auto faces = std::exchange(tier.faces, {});

    for (auto edge = 0; edge < outline.size(); ++edge)
    {
        auto from = outline[edge];
        auto to = outline[(edge + 1) % outline.size()];
        auto pier =
            0.5f - 0.5f * archedWallWidth / std::hypot(to.x - from.x, to.z - from.z);

        tier.outline.add(from);
        tier.faces.add(faces[edge]);

        if (pier <= 0.f)
            continue;

        for (auto share: {pier, 1.f - pier})
        {
            tier.outline.add(pointBetween(from, to, share));
            tier.faces.add(faces[edge]);
        }
    }

    return tier;
}

ArchedOpenings archedOpenings()
{
    // Of the wall shader's window on a loft.
    constexpr auto windowShare = 0.746f;

    auto openings = ArchedOpenings {};
    openings.width = archedWallWidth * windowShare;
    openings.springing = 75.9f;
    openings.bottom = heightOfStorey(firstArcadeStorey);
    openings.top = 77.72f;
    openings.baysPerSide = {baysOnTwentySecondStreet, baysOnAvenue, baysOnAvenue};

    return openings;
}

Tier attic()
{
    auto plan = RoundedPlan {{{{-10.72f, 26.97f}, 1.76f},
                              {{10.71f, 27.01f}, 1.76f},
                              {{-9.65f, -16.56f}, 2.06f}}};
    auto tier = tierOf(plan.outline({{1, 3}, {1, 4}, {1, 2}}), stone, atticRoofing);
    setStoreys(tier, atticStorey, atticStorey + 1);

    return tier;
}

Tier cornerShop()
{
    auto plan = RoundedPlan {{{{-12.74f, -21.82f}, 0.48f},
                              {{-9.23f, -22.70f}, 0.48f},
                              {{-12.54f, -30.14f}, 0.86f}}};
    auto tier = tierOf(plan.outline({{1, 2}, {1, 2}, {1, 2}}), shopBronze, roofing);
    tier.top = 4.4f;
    tier.groundStoreyHeight = tier.top;
    setFrontages(tier, Frontage::street);

    return tier;
}

World::Ring liftHouseRing(float halfWidth, float halfDepth)
{
    constexpr auto centre = World::PointXZ {-2.f, 17.f};

    return {{centre.x - halfWidth, centre.z + halfDepth},
            {centre.x + halfWidth, centre.z + halfDepth},
            {centre.x + halfWidth, centre.z - halfDepth},
            {centre.x - halfWidth, centre.z - halfDepth}};
}

constexpr auto liftHouseTop = 90.42f;

Tier liftHouse()
{
    auto tier =
        tierOf(liftHouseRing(4.93f, 5.91f), liftHouseBrick, liftHouseRoofing);
    tier.bottom = atticTop;
    tier.top = liftHouseTop;
    tier.firstStorey = atticStorey + 1;
    setFrontages(tier, Frontage::partyWall);

    return tier;
}

Solid liftHouseRoof()
{
    constexpr auto ridge = 91.5f;

    return {Frustum {liftHouseTop,
                     ridge,
                     liftHouseRing(4.93f, 5.91f),
                     liftHouseRing(2.9f, 2.05f)},
            liftHouseRoofing};
}

// A bay window. Its back is inside the wall.
struct Oriel
{
    World::Ring outline(float overhang = 0.f) const
    {
        constexpr auto depth = 0.94f;
        constexpr auto depthInWall = 0.1f;
        constexpr auto halfWidthInFront = 0.19f;

        // Enough to hide the bay's two windows, which the wall shader still draws.
        constexpr auto halfWidthInWall = 0.42f;

        auto bayWidth = side.length / (float) baysOnAvenue;
        auto middle = bayWidth * ((float) bay + 0.5f);
        auto inWall = bayWidth * halfWidthInWall + overhang;
        auto inFront = bayWidth * halfWidthInFront + overhang;

        return {side.at(middle - inWall, -depthInWall),
                side.at(middle - inFront, depth + overhang),
                side.at(middle + inFront, depth + overhang),
                side.at(middle + inWall, -depthInWall)};
    }

    Tier tier() const
    {
        auto tier = tierOf(outline(), stone, ornament);
        setStoreys(tier, firstStorey, endStorey);

        auto& back = tier.faces.back();
        back.frontage = Frontage::partyWall;

        return tier;
    }

    Solid ledgeAt(int storey) const
    {
        constexpr auto halfHeight = 0.105f;
        constexpr auto overhang = 0.13f;

        auto height = heightOfStorey(storey);
        auto ring = outline(overhang);

        return {Frustum {height - halfHeight, height + halfHeight, ring, ring},
                ornament};
    }

    static constexpr auto firstStorey = 6;
    static constexpr auto endStorey = 14;

    const RoundedPlan::Side& side;
    int bay = 0;
};

eacp::Vector<Oriel> oriels()
{
    auto found = eacp::Vector<Oriel> {};

    for (auto avenue: {1, 2})
        for (auto bay: {1, 4, 7})
            found.add({mainPlan().getSides()[avenue], bay});

    return found;
}
} // namespace

Landmark flatiron()
{
    auto landmark = Landmark {};
    landmark.name = "Flatiron Building";
    landmark.bins = {1016278};
    landmark.frame = {{-262.833f, -2260.408f}, 0.06275f};
    landmark.tiers = {flatironBase(),
                      cornerShop(),
                      mainTier(2, 4),
                      mainTier(4, 15),
                      mainTier(15, firstArcadeStorey),
                      arcade(),
                      mainTier(firstArcadeStorey + 2, atticStorey),
                      attic(),
                      liftHouse()};
    landmark.solids = flatironOrnament(mainPlan(), archedOpenings());
    landmark.solids.add(liftHouseRoof());

    for (auto& oriel: oriels())
    {
        landmark.tiers.add(oriel.tier());
        landmark.solids.add(oriel.ledgeAt(Oriel::firstStorey));
        landmark.solids.add(oriel.ledgeAt(Oriel::endStorey));
    }

    return landmark;
}
} // namespace blendiny::Landmarks
