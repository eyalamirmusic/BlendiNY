#include "LandmarkEntries.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace blendiny::Landmarks
{
namespace Woolworth
{
using eacp::Maths::Vec3;
using Shapes::Frontage;
using Shapes::SrgbColour;
using World::PointXZ;
using World::Ring;

// The sizes and colours are from districts/civic.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto terraCotta = SrgbColour {0xe0, 0xd6, 0xc1};
constexpr auto paleTerraCotta = SrgbColour {0xee, 0xe8, 0xdc};
constexpr auto beltCream = SrgbColour {0xda, 0xcf, 0xb8};
constexpr auto shoulderStone = SrgbColour {0xc9, 0xc3, 0xb7};
constexpr auto darkOpening = SrgbColour {0x5f, 0x64, 0x66};
constexpr auto copperRoof = SrgbColour {0x33, 0x63, 0x59};
constexpr auto verdigris = SrgbColour {0x49, 0x84, 0x78};

constexpr auto lowestStoreysTop = 17.f;
constexpr auto officesTop = 96.1f;
constexpr auto baseTop = 111.39f;
constexpr auto shoulderTop = 114.95f;

constexpr auto shoulderX = -11.42f;
constexpr auto shoulderZ = 13.69f;

constexpr auto facingEast = eacp::Maths::radians(90.f);

struct BaseSide
{
    PointXZ from;
    int bays = 0;
    Frontage frontage = Frontage::openSide;
};

// Two wings with a light court between them, open to the west.
constexpr auto baseSides =
    std::array {BaseSide {{-29.23f, 21.87f}, 7, Frontage::street},
                BaseSide {{29.24f, 21.87f}, 5, Frontage::street},
                BaseSide {{29.24f, -21.87f}, 7, Frontage::street},
                BaseSide {{-29.23f, -21.87f}, 2, Frontage::openSide},
                BaseSide {{-29.23f, -6.1f}, 4, Frontage::openSide},
                BaseSide {{-0.31f, -6.1f}, 2, Frontage::openSide},
                BaseSide {{-0.31f, 5.83f}, 4, Frontage::openSide},
                BaseSide {{-29.23f, 5.83f}, 2, Frontage::openSide}};

constexpr auto numBaseSides = (int) baseSides.size();

// Carries on upwards as the shaft.
constexpr auto broadwayFront = 1;

const BaseSide& baseSide(int index)
{
    return baseSides[(std::size_t) ((index + numBaseSides) % numBaseSides)];
}

Ring baseOutline()
{
    auto outline = Ring {};

    for (auto& side: baseSides)
        outline.add(side.from);

    return outline;
}

struct ShaftStage
{
    // Blendi's shaft stands 3 cm out over the Broadway front.
    static constexpr auto east = 29.21f;

    PointXZ centre() const { return {east - width * 0.5f, 0.f}; }

    float width = 0.f;
    float depth = 0.f;
    float bottom = 0.f;
    float top = 0.f;
    int storeys = 0;
    int firstStorey = 0;
    int middleWindows = 0;
};

constexpr auto shaftStages =
    std::array {ShaftStage {25.71f, 26.26f, baseTop, 177.42f, 17, 28, 5},
                ShaftStage {21.16f, 21.73f, 177.42f, 198.56f, 5, 45, 4},
                ShaftStage {20.95f, 18.84f, 198.56f, 213.5f, 3, 50, 4}};

// Of a face of the shaft. The rest is shared by its two outer bays.
constexpr auto middleBayShare = 0.406f;

constexpr auto crownAxis = PointXZ {18.77f, 0.f};

Tier inTerraCotta(Tier tier)
{
    constexpr auto creamTint = 17;

    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = creamTint;
    tier.look.strips = Shapes::StripStyle::marbleSpandrels;
    tier.wallColour = terraCotta;
    tier.roofColour = darkOpening;
    tier.faces.resize(tier.outline.size());

    return tier;
}

eacp::Vector<int> bays(int count, int windows)
{
    auto strips = eacp::Vector<int> {};
    strips.resize(count);
    std::ranges::fill(strips, windows);
    return strips;
}

Tier baseTier(Tier tier, int windowsPerBay)
{
    tier.outline = baseOutline();
    tier = inTerraCotta(std::move(tier));

    for (auto side = 0; side < numBaseSides; ++side)
    {
        tier.faces[side].strips = bays(baseSide(side).bays, windowsPerBay);

        if (tier.bottom == 0.f)
            tier.faces[side].frontage = baseSide(side).frontage;
    }

    return tier;
}

Tier shoulder(float side)
{
    constexpr auto width = 33.84f;
    constexpr auto depth = 13.73f;
    constexpr auto windowSpacing = 2.48f;

    auto tier = inTerraCotta({.bottom = baseTop,
                              .top = shoulderTop,
                              .firstStorey = 28,
                              .outline = Towers::centredBlock(
                                  {shoulderX, shoulderZ * side}, width, depth)});
    tier.wallColour = shoulderStone;

    for (auto face = 0; face < tier.faces.size(); ++face)
    {
        auto length = face % 2 == 0 ? width : depth;
        tier.faces[face].strips = bays((int) std::lround(length / windowSpacing), 1);
    }

    return tier;
}

// Beside the shaft, below a roof that leans against it.
Tier lowAttic(float side)
{
    constexpr auto centre = PointXZ {17.37f, 17.06f};

    auto tier = inTerraCotta({.bottom = baseTop,
                              .top = 113.895f,
                              .firstStorey = 28,
                              .outline = Towers::centredBlock(
                                  {centre.x, centre.z * side}, 22.99f, 7.05f)});
    Towers::makeBlank(tier, shoulderStone);

    return tier;
}

Tier shaftTier(const ShaftStage& stage)
{
    constexpr auto outerWindows = 3;
    constexpr auto outerBayShare = (1.f - middleBayShare) * 0.5f;

    auto corners = Towers::centredBlock(stage.centre(), stage.width, stage.depth);
    auto tier = Tier {.bottom = stage.bottom,
                      .top = stage.top,
                      .storeys = stage.storeys,
                      .firstStorey = stage.firstStorey};

    for (auto corner = 0; corner < corners.size(); ++corner)
    {
        auto from = corners[corner];
        auto to = corners[(corner + 1) % corners.size()];

        for (auto share: {0.f, outerBayShare, outerBayShare + middleBayShare})
            tier.outline.add({from.x + (to.x - from.x) * share,
                              from.z + (to.z - from.z) * share});
    }

    tier = inTerraCotta(std::move(tier));

    for (auto face = 0; face < tier.faces.size(); ++face)
    {
        auto isMiddle = face % 3 == 1;
        tier.faces[face].strips = {isMiddle ? stage.middleWindows : outerWindows};
    }

    return tier;
}

eacp::Vector<Tier> tiers()
{
    auto all = eacp::Vector<Tier> {
        baseTier({.top = lowestStoreysTop, .storeys = 4, .groundStoreyHeight = 5.f},
                 2),
        baseTier({.bottom = lowestStoreysTop,
                  .top = officesTop,
                  .storeys = 20,
                  .firstStorey = 4},
                 3),
        baseTier(
            {.bottom = officesTop, .top = baseTop, .storeys = 4, .firstStorey = 24},
            3)};

    for (auto side: {-1.f, 1.f})
        all.add({shoulder(side), lowAttic(side)});

    for (auto& stage: shaftStages)
        all.add(shaftTier(stage));

    return all;
}

// Of a horizontal band along a wall.
struct Ledge
{
    float bottom = 0.f;
    float top = 0.f;
    float intoTheWall = 0.1f;
    float outOfTheWall = 0.f;
};

constexpr auto parapetInside = 0.35f;
constexpr auto parapetReach = 0.62f;

// Reaches out beyond the piers above and below it, so that those above stand on it.
constexpr Ledge parapetAround(float roof)
{
    return {roof - 1.05f, roof + 0.45f, parapetInside, parapetReach};
}

// How far a ledge carries on beyond an end of its wall, to meet the next one.
float overlapAt(const Ledge& ledge, bool isOuterCorner)
{
    return isOuterCorner ? ledge.outOfTheWall : ledge.intoTheWall;
}

bool isOuterCorner(int side)
{
    return side != 5 && side != 6;
}

Slab plate(
    float middle, float width, float bottom, float top, float back, float front)
{
    return box({middle, (bottom + top) * 0.5f, (back + front) * 0.5f},
               {width, top - bottom, front - back});
}

// Upright, and pointed towards the street.
Solid pointedPier(float across, float bottom, float top)
{
    constexpr auto halfWidth = 0.44f;
    constexpr auto intoTheWall = 0.1f;
    constexpr auto outOfTheWall = 0.6f;

    auto plan = Ring {{across + halfWidth, -intoTheWall},
                      {across - halfWidth, -intoTheWall},
                      {across, outOfTheWall}};

    return {Frustum {bottom, top, plan, plan}, terraCotta};
}

Solid finial(float across)
{
    constexpr auto foot = parapetAround(baseTop).top - 0.05f;
    constexpr auto height = 1.9f;
    constexpr auto outOfTheWall = 0.2f;

    return {Frustum {foot,
                     foot + height,
                     Towers::centredBlock({across, outOfTheWall}, 0.56f, 0.56f),
                     Towers::centredBlock({across, outOfTheWall}, 0.06f, 0.06f)},
            paleTerraCotta};
}

// In its solids x is along the wall from the middle, and z is outwards from it.
SolidGroup trimOfBaseSide(int index)
{
    constexpr auto belowGround = -4.f;
    constexpr auto beltHeights = std::array {17.11f, 36.78f, 56.56f, 76.41f, 96.14f};

    auto& side = baseSide(index);
    auto from = side.from;
    auto to = baseSide(index + 1).from;
    auto length = std::hypot(to.x - from.x, to.z - from.z);

    auto group = SolidGroup {};
    group.places.add(Frame {{(from.x + to.x) * 0.5f, (from.z + to.z) * 0.5f},
                            std::atan2(from.z - to.z, to.x - from.x)});

    auto addLedge = [&](const Ledge& ledge, SrgbColour colour)
    {
        auto left = overlapAt(ledge, isOuterCorner(index));
        auto right = overlapAt(ledge, isOuterCorner((index + 1) % numBaseSides));

        group.solids.add({plate((right - left) * 0.5f,
                                length + left + right,
                                ledge.bottom,
                                ledge.top,
                                -ledge.intoTheWall,
                                ledge.outOfTheWall),
                          colour});
    };

    for (auto height: beltHeights)
        addLedge({.bottom = height - 0.13f,
                  .top = height + 0.13f,
                  .outOfTheWall = 0.343f},
                 beltCream);

    addLedge(parapetAround(baseTop), terraCotta);

    for (auto bay = 1; bay < side.bays; ++bay)
    {
        auto across = length * ((float) bay / (float) side.bays - 0.5f);
        group.solids.add(pointedPier(across, belowGround, baseTop));

        if (index != broadwayFront)
            group.solids.add(finial(across));
    }

    return group;
}

struct PinnacleSize
{
    float foot = 0.f;
    float radius = 0.f;
    float height = 0.f;
};

SolidGroup pinnacles(const PinnacleSize& size,
                     SrgbColour colour,
                     eacp::Vector<Frame> places)
{
    constexpr auto numSides = 8;
    constexpr auto halfSide = eacp::Maths::radians(180.f) / (float) numSides;
    constexpr auto drumShare = 0.76f;
    constexpr auto smallestWithOpenings = 1.f;

    auto [foot, radius, height] = size;
    auto drum = radius * drumShare;

    auto profile = Lathe {{{foot, drum},
                           {foot + height * 0.57f, drum},
                           {foot + height * 0.62f, radius},
                           {foot + height * 0.68f, radius * 0.776f},
                           {foot + height, 0.018f}},
                          numSides};

    auto group = SolidGroup {std::move(places)};
    group.solids.add({std::move(profile), colour, 1, halfSide});

    if (radius > smallestWithOpenings)
    {
        auto wall = drum * std::cos(halfSide);
        group.solids.add({plate(0.f,
                                radius * 0.32f,
                                foot + height * 0.08f,
                                foot + height * 0.54f,
                                wall - 0.1f,
                                wall + 0.04f),
                          darkOpening,
                          numSides});
    }

    return group;
}

// At the four corners of a rectangle.
eacp::Vector<Frame> cornersOf(PointXZ centre, float halfWidth, float halfDepth)
{
    auto places = eacp::Vector<Frame> {};

    for (auto corner: Towers::centredBlock(centre, 2.f * halfWidth, 2.f * halfDepth))
        places.add(Frame {corner});

    return places;
}

void addBaseCorners(Landmark& landmark)
{
    constexpr auto belowGround = -4.f;
    constexpr auto postSide = 1.1f;
    constexpr auto insideTheCorner = 0.15f;

    auto places = eacp::Vector<Frame> {};

    for (auto side = 0; side < numBaseSides; ++side)
    {
        if (!isOuterCorner(side))
            continue;

        auto towards = [](float from, float to)
        {
            return to > from ? insideTheCorner : to < from ? -insideTheCorner : 0.f;
        };

        auto corner = baseSide(side).from;
        auto before = baseSide(side - 1).from;
        auto after = baseSide(side + 1).from;

        auto middle = PointXZ {
            corner.x + towards(corner.x, before.x) + towards(corner.x, after.x),
            corner.z + towards(corner.z, before.z) + towards(corner.z, after.z)};
        places.add(Frame {middle});
    }

    auto posts = SolidGroup {places};
    posts.solids.add(Towers::blockBetween(
        {}, postSide, postSide, belowGround, baseTop, terraCotta));
    landmark.solidGroups.add(std::move(posts));
    landmark.solidGroups.add(
        pinnacles({baseTop, 0.75f, 4.4f}, paleTerraCotta, places));
}

void addShaftPiers(eacp::Vector<Solid>& solids,
                   const ShaftStage& stage,
                   float faceWidth,
                   float wall,
                   float turn)
{
    constexpr auto betweenBays = middleBayShare * 0.5f;
    constexpr auto depthInTheWall = 0.2f;

    auto add = [&](float middle, float width, float outOfTheWall, SrgbColour colour)
    {
        for (auto side: {-1.f, 1.f})
            solids.add({plate(middle * side,
                              width,
                              stage.bottom,
                              stage.top,
                              wall - depthInTheWall,
                              wall + outOfTheWall),
                        colour,
                        2,
                        turn});
    };

    add(faceWidth * betweenBays, 0.94f, 0.393f, terraCotta);
    add(faceWidth * betweenBays, 0.3f, 0.536f, paleTerraCotta);
    add(faceWidth * 0.5f - 0.39f, 1.03f, 0.554f, terraCotta);

    auto ledge = parapetAround(stage.top);
    solids.add({plate(0.f,
                      faceWidth + 2.f * ledge.outOfTheWall,
                      ledge.bottom,
                      ledge.top,
                      wall - ledge.intoTheWall,
                      wall + ledge.outOfTheWall),
                terraCotta,
                2,
                turn});
}

void addShaftTrim(Landmark& landmark)
{
    constexpr auto pinnacleInset = 0.75f;
    constexpr auto pinnacleFoot = 2.38f;

    for (auto& stage: shaftStages)
    {
        auto halfWidth = stage.width * 0.5f;
        auto halfDepth = stage.depth * 0.5f;

        auto trim = SolidGroup {};
        trim.places.add(Frame {stage.centre()});
        addShaftPiers(trim.solids, stage, stage.width, halfDepth, 0.f);
        addShaftPiers(trim.solids, stage, stage.depth, halfWidth, facingEast);
        landmark.solidGroups.add(std::move(trim));
    }

    auto addPinnacles = [&](const ShaftStage& stage, float radius, float height)
    {
        landmark.solidGroups.add(
            pinnacles({stage.top - pinnacleFoot, radius, height},
                      paleTerraCotta,
                      cornersOf(stage.centre(),
                                stage.width * 0.5f - pinnacleInset,
                                stage.depth * 0.5f - pinnacleInset)));
    };

    addPinnacles(shaftStages[0], 1.13f, 10.56f);
    addPinnacles(shaftStages[1], 1.51f, 14.78f);
}

// A roof that is the same all along x. Its section is seen from the east, so its
// corners' `across` is uptown, and it is mirrored for the wing on the uptown side.
Solid roofAlong(eacp::Vector<Slab::Corner> section,
                float west,
                float east,
                float side)
{
    if (side < 0.f)
    {
        for (auto& corner: section)
            corner.across = -corner.across;

        std::ranges::reverse(section);
    }

    return {Slab {std::move(section), west, east}, copperRoof, 1, facingEast};
}

void addShoulderSeams(eacp::Vector<Solid>& solids, float middle, float eave)
{
    constexpr auto spacing = 3.16f;
    constexpr auto seamsPerHalf = 5;
    constexpr auto thickness = 0.16f;

    for (auto seam = -seamsPerHalf; seam <= seamsPerHalf; ++seam)
        for (auto slope: {-1.f, 1.f})
        {
            auto x = shoulderX + spacing * (float) seam;
            solids.add({Beam {{x, 114.9f, middle + slope * eave},
                              {x, 118.5f, middle + slope * 0.1f},
                              thickness},
                        verdigris});
        }
}

void addShoulderRoofs(Landmark& landmark)
{
    constexpr auto eave = 7.16f;
    constexpr auto halfLength = 17.305f;

    auto roofs = SolidGroup {};
    roofs.places.add(Frame {});

    for (auto side: {-1.f, 1.f})
    {
        roofs.solids.add(roofAlong({{-shoulderZ - eave, 114.7f},
                                    {-shoulderZ + eave, 114.7f},
                                    {-shoulderZ + eave, 114.87f},
                                    {-shoulderZ, 118.55f},
                                    {-shoulderZ - eave, 114.87f}},
                                   shoulderX - halfLength,
                                   shoulderX + halfLength,
                                   side));
        addShoulderSeams(roofs.solids, shoulderZ * side, eave - 0.05f);

        roofs.solids.add(roofAlong({{-20.91f, 113.5f},
                                    {-13.f, 113.5f},
                                    {-13.f, 116.53f},
                                    {-20.91f, 113.9f}},
                                   5.705f,
                                   29.135f,
                                   side));
    }

    landmark.solidGroups.add(std::move(roofs));
}

// Small square towers with copper caps, at the ends of the shoulders.
void addPavilions(Landmark& landmark)
{
    constexpr auto top = 118.305f;
    constexpr auto centre = PointXZ {0.065f, 0.f};

    auto places = cornersOf(centre, 25.015f, 17.f);

    auto walls = SolidGroup {places};
    walls.solids.add(
        Towers::blockBetween({}, 5.57f, 6.01f, baseTop - 0.1f, top, beltCream));
    landmark.solidGroups.add(std::move(walls));
    landmark.solidGroups.add(
        pinnacles({top - 0.885f, 3.61f, 5.57f}, verdigris, places));
}

Lathe needle()
{
    return {{{228.71f, 5.56f},
             {229.41f, 5.72f},
             {232.41f, 5.35f},
             {237.42f, 1.92f},
             {239.16f, 0.41f},
             {241.4f, 0.021f}},
            8};
}

void addPyramidTrim(eacp::Vector<Solid>& solids)
{
    constexpr auto numSides = 4;
    constexpr auto dormersPerHalf = 2;
    constexpr auto dormerSpacing = 2.78f;
    constexpr auto seamsPerHalf = 3;
    constexpr auto seamThickness = 0.16f;

    for (auto dormer = -dormersPerHalf; dormer <= dormersPerHalf; ++dormer)
    {
        auto across = dormerSpacing * (float) dormer;
        solids.add({box({across, 215.71f, 8.94f}, {0.864f, 1.41f, 0.76f}),
                    darkOpening,
                    numSides});
        solids.add({box({across, 216.45f, 8.97f}, {1.04f, 0.29f, 0.891f}),
                    paleTerraCotta,
                    numSides});
    }

    for (auto seam = -seamsPerHalf; seam <= seamsPerHalf; ++seam)
    {
        auto across = (float) seam;
        solids.add({Beam {{across * 2.67f, 213.79f, 9.64f},
                          {across * 1.32f, 228.82f, 4.86f},
                          seamThickness},
                    copperRoof,
                    numSides});
    }

    solids.add(
        {plate(0.f, 1.98f, 228.75f, 231.73f, 4.6f, 5.36f), darkOpening, numSides});
}

void addCrown(Landmark& landmark)
{
    constexpr auto footHalfSide = 9.765f;
    constexpr auto topHalfSide = 4.865f;
    constexpr auto halfNeedleSide = eacp::Maths::radians(22.5f);

    landmark.solidsAxis = crownAxis;
    landmark.solids.add(
        {Frustum {213.42f,
                  228.82f,
                  Towers::centredBlock({}, 2.f * footHalfSide, 2.f * footHalfSide),
                  Towers::centredBlock({}, 2.f * topHalfSide, 2.f * topHalfSide)},
         verdigris});
    landmark.solids.add({needle(), copperRoof, 1, halfNeedleSide});
    addPyramidTrim(landmark.solids);

    landmark.solidGroups.add(pinnacles({209.43f, 1.092f, 10.56f},
                                       paleTerraCotta,
                                       cornersOf(crownAxis, 9.22f, 8.59f)));
}
} // namespace Woolworth

Landmark woolworth()
{
    auto landmark = Landmark {.name = "Woolworth Building",
                              .bins = {1087167},
                              .frame = {{111.43f, 1270.69f}, 0.02696f},
                              .tiers = Woolworth::tiers(),
                              .streetWalls = {Woolworth::baseOutline()}};

    for (auto side = 0; side < Woolworth::numBaseSides; ++side)
        landmark.solidGroups.add(Woolworth::trimOfBaseSide(side));

    Woolworth::addBaseCorners(landmark);
    Woolworth::addShoulderRoofs(landmark);
    Woolworth::addPavilions(landmark);
    Woolworth::addShaftTrim(landmark);
    Woolworth::addCrown(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
