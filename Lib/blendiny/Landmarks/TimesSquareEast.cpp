#include "SignBoards.h"
#include "SignPictures.h"
#include "TimesSquareSigns.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>

// The sizes and places are from districts/times.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The pictures are not.
namespace blendiny::Landmarks::TimesSquareSigns
{
namespace BowTie
{
using namespace SignBoards;
using World::PointXZ;

constexpr auto northEast = PointXZ {38.29f, -30.42f};
constexpr auto northWest = PointXZ {-35.88f, -30.44f};
constexpr auto westNorth = PointXZ {-38.29f, -27.28f};
constexpr auto westSouth = PointXZ {-30.45f, 20.63f};
constexpr auto southWest = PointXZ {-22.43f, 30.43f};
constexpr auto southEast = PointXZ {27.51f, 30.44f};

constexpr auto roof = 18.f;
constexpr auto upperMiddle = 27.56f;
constexpr auto upperHeight = 17.64f;

// Posts on the roof behind a sign above it, held by struts from further back.
void addRack(SolidGroup& group, float along, float width, float top)
{
    constexpr auto spacing = 4.f;
    constexpr auto foot = roof - 0.3f;
    constexpr auto behind = -0.5f;

    auto numGaps = (int) std::ceil(width / spacing);
    auto step = (width - 0.6f) / (float) numGaps;

    for (auto post = 0; post <= numGaps; ++post)
    {
        auto x = along + ((float) post - (float) numGaps * 0.5f) * step;
        group.solids.add(block(
            {x, (foot + top) * 0.5f, behind}, {0.26f, top - foot, 0.5f}, steel));
        group.solids.add(
            bar({x, foot, -4.6f}, {x, top - 4.f, behind}, 0.18f, steel));
    }

    for (auto share: {0.2f, 0.55f, 0.9f})
        group.solids.add(block({along, std::lerp(roof, top, share), behind - 0.1f},
                               {width - 0.4f, 0.2f, 0.2f},
                               steel));
}

SolidGroup avenueSide()
{
    using namespace SignPictures;

    constexpr auto width = 23.7f;
    constexpr auto north = -12.23f;
    constexpr auto south = 11.84f;

    auto group = signsOn({westNorth, westSouth},
                         {{violet, north, upperMiddle, 0.45f, width, upperHeight},
                          {tiles, south, upperMiddle, 0.45f, width, upperHeight},
                          {sunrise, -18.27f, 11.69f, 1.f, 6.5f, 12.19f},
                          {blueNews, 1.51f, 11.14f, 0.97f, 16.46f, 3.7f},
                          {berries, 19.47f, 11.69f, 1.f, 6.5f, 12.19f}});

    for (auto along: {north, south})
        addRack(group, along, width, 36.2f);

    return group;
}

SolidGroup cornerSide()
{
    using namespace SignPictures;

    constexpr auto width = 11.7f;
    auto group = signsOn({westSouth, southWest},
                         {{awning, 0.f, upperMiddle, 0.48f, width, upperHeight},
                          {pennant, 0.f, 12.07f, 1.f, 9.9f, 5.69f}});
    addRack(group, 0.f, width, 36.2f);
    return group;
}

SolidGroup southSide()
{
    using namespace SignPictures;

    constexpr auto along = -11.f;
    constexpr auto width = 26.5f;

    auto group = signsOn({southWest, southEast},
                         {{garden, along, upperMiddle, 0.48f, width, upperHeight},
                          {pennant, -10.46f, 12.07f, 1.f, 13.66f, 5.69f}});
    addRack(group, along, width, 36.2f);
    return group;
}

// One sign in the original, parted where our roof is.
SolidGroup northSide()
{
    using namespace SignPictures;

    constexpr auto along = 22.f;
    constexpr auto width = 29.76f;

    auto group = signsOn({northEast, northWest},
                         {{lagoon, along, 24.72f, 0.7f, width, 12.06f},
                          {quilt, along, 12.3f, 0.7f, width, 11.34f}});
    addRack(group, along, width, 30.6f);
    return group;
}
} // namespace BowTie

namespace Seven
{
using namespace SignBoards;
using World::PointXZ;

constexpr auto northWest = PointXZ {-20.94f, -29.12f};
constexpr auto southWest = PointXZ {-20.8f, 29.18f};
constexpr auto southEast = PointXZ {20.94f, 29.08f};
constexpr auto northEast = PointXZ {5.23f, -29.2f};

SolidGroup northSide()
{
    using namespace SignPictures;

    constexpr auto along = 0.344f;
    constexpr auto middle = 165.85f;

    auto group = signsOn({northEast, northWest},
                         {{taffeta, -6.337f, 13.493f, 1.745f, 13.656f, 14.781f},
                          {lagoon, 6.79f, 13.622f, 1.156f, 12.18f, 13.721f}});

    group.solids.add(block({along, middle, 1.15f}, {15.8f, 10.8f, 2.6f}, steel));
    group.solids.add(sign(tiles, {along, middle, 2.62f}, 16.154f, 11.278f, 0.4f));
    return group;
}

void addSigns(Landmark& landmark)
{
    using namespace SignPictures;

    auto& groups = landmark.solidGroups;
    groups.add(northSide());
    groups.add(signsOn({southWest, southEast},
                       {{leaf, 12.27f, 11.921f, 0.758f, 16.146f, 8.233f}}));
    groups.add(signsOn({southEast, northEast},
                       {{sunrise, 18.533f, 13.392f, 1.21f, 21.777f, 14.443f},
                        {pennant, -18.756f, 12.963f, 0.813f, 20.89f, 9.927f}}));
    groups.add(signsOn({northWest, southWest},
                       {{berries, -17.823f, 13.222f, 1.076f, 21.403f, 13.644f},
                        {violet, 0.f, 15.554f, 0.947f, 12.852f, 8.376f},
                        {garden, 17.935f, 13.382f, 1.173f, 21.213f, 14.244f}}));
}
} // namespace Seven

namespace Four
{
using namespace SignBoards;
using World::PointXZ;

constexpr auto northEast = PointXZ {37.75f, -30.49f};
constexpr auto northWest = PointXZ {-29.84f, -30.02f};
constexpr auto westNorth = PointXZ {-37.54f, -19.29f};
constexpr auto westSouth = PointXZ {-26.21f, 20.57f};

// The round corners of the building. The signs end where the flat walls beside
// them come forward, before the original's.
void addDrums(Landmark& landmark)
{
    using namespace SignPictures;

    constexpr auto northAxis = PointXZ {-29.61f, -21.71f};
    constexpr auto southAxis = PointXZ {-14.46f, 18.48f};
    constexpr auto depth = 1.3f;

    auto& groups = landmark.solidGroups;
    groups.add(
        drumSign(northAxis, {garden, 2.94f, 5.2f, 25.71f, 8.54f, 36.57f}, depth));
    groups.add(
        drumSign(northAxis, {amberNews, 2.8f, 5.33f, 5.55f, 8.99f, 2.6f}, depth));
    groups.add(
        drumSign(northAxis, {pennant, 2.88f, 5.25f, 47.4f, 8.66f, 5.63f}, depth));
    groups.add(
        drumSign(southAxis, {berries, -1.49f, 0.2f, 15.41f, 12.3f, 12.81f}, depth));
}

// A housing on the roof with four square signs.
void addCrown(Landmark& landmark)
{
    constexpr auto axis = PointXZ {6.97f, -3.14f};
    constexpr auto width = 21.17f;
    constexpr auto middle = 235.27f;

    auto signs = SolidGroup {
        {}, {sign(SignPictures::violet, {0.f, middle, 10.91f}, width, width, 0.6f)}};

    for (auto side = 0; side < 4; ++side)
        signs.places.add({axis, (float) side * eacp::Maths::halfPi});

    landmark.solidGroups.add(
        {{{axis, 0.f}},
         {block({0.f, middle - 0.1f, 0.f}, {21.2f, 22.6f, 21.2f}, cabinet)}});
    landmark.solidGroups.add(std::move(signs));
}

void addSigns(Landmark& landmark)
{
    using namespace SignPictures;

    auto& groups = landmark.solidGroups;
    addDrums(landmark);
    groups.add(signsOn({westNorth, westSouth},
                       {{quilt, 0.13f, 19.22f, 0.87f, 23.77f, 18.29f},
                        {taffeta, 0.13f, 33.78f, 0.87f, 23.77f, 10.26f},
                        {amberNews, 0.13f, 8.06f, 0.72f, 22.96f, 1.67f}}));
    groups.add(signsOn({northEast, northWest},
                       {{lagoon, 14.6f, 23.88f, 1.38f, 21.77f, 28.75f},
                        {awning, 14.6f, 42.95f, 1.4f, 21.77f, 8.62f},
                        {amberNews, 14.6f, 7.13f, 0.55f, 21.39f, 1.75f}}));
    addCrown(landmark);
}
} // namespace Four

Landmark bowTieBuilding()
{
    auto landmark =
        keptBuilding("Bow Tie Building", 1022624, {-928.606f, -3988.602f});
    landmark.solidGroups = {BowTie::avenueSide(),
                            BowTie::cornerSide(),
                            BowTie::southSide(),
                            BowTie::northSide()};
    return landmark;
}

Landmark sevenTimesSquare()
{
    auto landmark =
        keptBuilding("Seven Times Square", 1086069, {-933.719f, -3736.748f});
    Seven::addSigns(landmark);
    return landmark;
}

Landmark fourTimesSquare()
{
    auto landmark =
        keptBuilding("Four Times Square", 1085682, {-887.658f, -3831.76f});
    Four::addSigns(landmark);
    return landmark;
}
} // namespace blendiny::Landmarks::TimesSquareSigns
