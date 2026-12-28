#include "SignBoards.h"
#include "SignPictures.h"
#include "TimesSquareSigns.h"

#include <initializer_list>

// The sizes and places are from districts/times.js, duffy.js and duffyMarquis.js in
// Blendi's Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
// The pictures are not.
namespace blendiny::Landmarks::TimesSquareSigns
{
namespace Astor
{
using namespace SignBoards;
using World::PointXZ;

constexpr auto southEast = PointXZ {47.06f, 24.53f};
constexpr auto northEast = PointXZ {46.78f, -25.01f};

SolidGroup avenueSide()
{
    using namespace SignPictures;

    constexpr auto toTheSide = 18.5f;
    constexpr auto height = 14.63f;
    constexpr auto middle = 14.94f;

    return signsOn({southEast, northEast},
                   {{leaf, -toTheSide, middle, 1.5f, 11.5f, height},
                    {berries, toTheSide, middle, 1.5f, 11.5f, height},
                    {pennant, 0.f, 18.68f, 1.f, 24.947f, 4.79f},
                    {amberNews, 0.f, 11.32f, 1.f, 12.72f, 1.897f},
                    {blueNews, 0.f, 6.67f, 1.6f, 48.76f, 1.426f}});
}

// A narrow picture that faces the street beside each of the tall ones.
SolidGroup returnSide(const Edge& edge, const Shapes::ScreenPicture& picture)
{
    return signsOn(edge, {{picture, 0.f, 14.94f, 0.12f, 1.7f, 14.63f}});
}

void addSigns(Landmark& landmark)
{
    constexpr auto wall = 46.6f;
    constexpr auto front = 48.4f;
    constexpr auto south = southEast.z;
    constexpr auto north = northEast.z;

    landmark.solidGroups = {
        avenueSide(),
        returnSide({{wall, south}, {front, south}}, SignPictures::leaf),
        returnSide({{front, north}, {wall, north}}, SignPictures::berries)};
}
} // namespace Astor

namespace Marriott
{
using namespace SignBoards;
using Shapes::ScreenPicture;
using World::PointXZ;

// Clear of the ground floor and its round tower.
constexpr auto southWest = PointXZ {31.9f, 30.8f};
constexpr auto southEast = PointXZ {62.6f, 30.8f};
constexpr auto eastSouth = PointXZ {65.4f, 28.2f};
constexpr auto towerSouth = PointXZ {63.3f, 4.5f};
constexpr auto towerMiddle = PointXZ {62.2f, -4.1f};
constexpr auto towerNorth = PointXZ {57.9f, -14.6f};
constexpr auto eastNorth = PointXZ {54.6f, -29.3f};
constexpr auto northEast = PointXZ {53.2f, -30.8f};
constexpr auto northWest = PointXZ {36.f, -30.8f};

// The long housing before the front, which stands on the roof of the ground floor.
SolidGroup housing(const Edge& edge)
{
    constexpr auto bottom = 7.2f;
    constexpr auto top = 31.6f;
    constexpr auto front = -0.3f;
    constexpr auto depth = 1.8f;

    return {{edge.frame()},
            {block({0.f, (bottom + top) * 0.5f, front - depth * 0.5f},
                   {edge.length(), top - bottom, depth},
                   cabinet)}};
}

// Side by side, from end to end.
void addRow(SolidGroup& group,
            float length,
            float middle,
            float height,
            std::initializer_list<ScreenPicture> pictures)
{
    constexpr auto depth = 0.6f;
    constexpr auto gap = 0.4f;

    auto place = length / (float) pictures.size();
    auto along = (place - length) * 0.5f;

    for (auto& picture: pictures)
    {
        group.solids.add(
            sign(picture, {along, middle, 0.f}, place - gap, height, depth));
        along += place;
    }
}

SolidGroup front(const Edge& edge,
                 std::initializer_list<ScreenPicture> above,
                 std::initializer_list<ScreenPicture> below)
{
    auto group = housing(edge);
    addRow(group, edge.length(), 23.97f, 13.9f, above);
    addRow(group, edge.length(), 11.91f, 8.68f, below);
    return group;
}

void addSigns(Landmark& landmark)
{
    using namespace SignPictures;

    landmark.solidGroups = {
        front({southWest, southEast}, {taffeta, lagoon}, {quilt, leaf, sunrise}),
        front({southEast, eastSouth}, {lagoon}, {berries}),
        front({eastSouth, towerSouth}, {lagoon}, {sunrise, tiles}),
        front({towerSouth, towerMiddle}, {violet}, {awning}),
        front({towerMiddle, towerNorth}, {violet}, {garden}),
        front({towerNorth, eastNorth}, {quilt}, {sunrise}),
        housing({eastNorth, northEast}),
        front({northEast, northWest}, {leaf}, {berries, pennant})};
}
} // namespace Marriott

namespace Three
{
using namespace SignBoards;
using World::PointXZ;

constexpr auto chamferEast = PointXZ {25.13f, -27.36f};
constexpr auto chamferNorth = PointXZ {21.76f, -30.57f};
constexpr auto northWest = PointXZ {-20.3f, -30.68f};

// Round the corner to 43rd Street, under the tall blade.
void addCorner(Landmark& landmark)
{
    using namespace SignPictures;

    constexpr auto depth = 1.7f;
    constexpr auto gapAtCorner = 0.5f;
    constexpr auto eastSouth = PointXZ {26.42f, -13.015f};
    constexpr auto eastNorth = PointXZ {26.42f, -27.525f};
    constexpr auto northEast = PointXZ {22.48f, -31.465f};
    constexpr auto northEnd = PointXZ {13.937f, -31.465f};

    auto add = [&](const Edge& edge, const Picture& picture)
    {
        auto width = edge.length() - gapAtCorner;
        landmark.solidGroups.add(
            {{edge.frame()},
             {sign(picture, {0.f, 19.205f, 0.f}, width, 24.384f, depth),
              sign(redNews, {0.f, 5.95f, 0.f}, width, 1.113f, depth)}});
    };

    add({eastSouth, eastNorth}, violet);
    add({eastNorth, northEast}, tiles);
    add({northEast, northEnd}, violet);
}

void addSigns(Landmark& landmark)
{
    using namespace SignPictures;

    constexpr auto drumAxis = PointXZ {11.94f, 18.08f};

    auto& groups = landmark.solidGroups;
    groups.add(
        drumSign(drumAxis, {quilt, -0.7f, 1.85f, 14.13f, 13.2f, 14.38f}, 1.f));
    addCorner(landmark);
    groups.add(signsOn({chamferEast, chamferNorth},
                       {{taffeta, 0.f, 65.482f, 1.27f, 5.54f, 51.522f}}));
    groups.add(signsOn({chamferNorth, northWest},
                       {{garden, -0.74f, 16.07f, 1.1f, 24.36f, 10.25f},
                        {amberNews, -0.74f, 8.61f, 1.1f, 24.36f, 2.88f}}));
}
} // namespace Three

Landmark astorPlaza()
{
    auto landmark =
        keptBuilding("One Astor Plaza", 1024714, {-1048.083f, -3980.892f});
    Astor::addSigns(landmark);
    return landmark;
}

Landmark marriottMarquis()
{
    auto landmark =
        keptBuilding("Marriott Marquis", 1024727, {-1079.163f, -4057.928f});
    Marriott::addSigns(landmark);
    return landmark;
}

Landmark threeTimesSquare()
{
    auto landmark =
        keptBuilding("Three Times Square", 1024686, {-1016.118f, -3823.494f});
    Three::addSigns(landmark);
    return landmark;
}
} // namespace blendiny::Landmarks::TimesSquareSigns
