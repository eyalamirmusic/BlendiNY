#include "LandmarkEntries.h"
#include "PennSite.h"
#include "RoofsAndPanels.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace blendiny::Landmarks
{
// The sizes and colours are from districts/penn.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace Farley
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

constexpr auto limestone = SrgbColour {0xcf, 0xc6, 0xb8};
constexpr auto shadedStone = SrgbColour {0x87, 0x7f, 0x77};
constexpr auto windowGlass = SrgbColour {0x33, 0x41, 0x54};
constexpr auto windowIron = SrgbColour {0x36, 0x36, 0x38};
constexpr auto darkDoor = SrgbColour {0x19, 0x1e, 0x24};
constexpr auto bronze = SrgbColour {0x7a, 0x5c, 0x3b};
constexpr auto roofSteel = SrgbColour {0x92, 0x98, 0x9f};
constexpr auto membrane = SrgbColour {0xba, 0xba, 0xbb};
constexpr auto vaultGlass = SrgbColour {0x4f, 0x6e, 0x81};

constexpr auto sides = std::array {-1.f, 1.f};

// The street falls by 0.6 m towards Ninth Avenue.
constexpr auto foot = -1.f;

constexpr auto halfWidth = 56.94f;
constexpr auto back = -227.887f;
constexpr auto wallTop = 28.392f;
constexpr auto porchWall = -6.798f;
constexpr auto friezeBack = -8.19f;

// The court between the wings, over the train hall.
constexpr auto halfCourt = 38.53f;
constexpr auto courtBack = -96.f;
constexpr auto courtFront = -21.654f;

constexpr auto podiumTop = 6.17f;
constexpr auto stepsEnd = 13.62f;
constexpr auto halfPodium = 43.782f;

constexpr auto numColumns = 20;
constexpr auto columnPitch = 4.32f;

constexpr auto pavilionMiddle = 51.51f;
constexpr auto pavilionWidth = 15.692f;
constexpr auto pavilionFront = 0.61f;
constexpr auto pavilionBack = -18.084f;

// Of the pilasters and courses on the sides and the back.
constexpr auto elevationReach = 0.63f;

// A horizontal band along a wall.
struct Course
{
    float middle = 0.f;
    float height = 0.f;
    float depth = 0.f;
};

struct Parts
{
    void add(SrgbColour colour, const Vec3& middle, const Vec3& size)
    {
        solids.add({.shape = box(middle, size), .colour = colour});
    }

    // Between two distances from the front, in the middle of the building unless
    // `across` says otherwise.
    void addBlock(SrgbColour colour,
                  float width,
                  std::array<float, 2> depths,
                  std::array<float, 2> heights,
                  float across = 0.f)
    {
        auto [from, to] = depths;
        auto [bottom, top] = heights;
        add(colour,
            {across, (bottom + top) * 0.5f, (from + to) * 0.5f},
            {width, top - bottom, to - from});
    }

    void addCourses(float width, float outwards, std::span<const Course> courses)
    {
        for (auto& [middle, height, depth]: courses)
            add(limestone, {0.f, middle, outwards}, {width, height, depth});
    }

    eacp::Vector<Solid> solids {};
};

void addBody(Parts& parts)
{
    constexpr auto wing = halfWidth - halfCourt;
    constexpr auto width = 2.f * halfWidth;

    auto addWithRoof =
        [&](float blockWidth, std::array<float, 2> depths, float across)
    {
        constexpr auto roof = std::array {wallTop - 0.1f, wallTop + 0.035f};
        constexpr auto edge = 0.08f;
        auto [from, to] = depths;

        parts.addBlock(limestone, blockWidth, depths, {foot, wallTop}, across);
        parts.addBlock(membrane,
                       blockWidth - 2.f * edge,
                       {from + edge, std::min(to - edge, friezeBack)},
                       roof,
                       across);
    };

    addWithRoof(width, {back, courtBack}, 0.f);
    addWithRoof(width, {courtFront, porchWall}, 0.f);

    for (auto side: sides)
        addWithRoof(wing, {courtBack, courtFront}, side * (halfWidth - wing * 0.5f));
}

void addRoof(Parts& parts)
{
    constexpr auto terrace = -176.276f;
    constexpr auto attic = -177.416f;

    parts.add(membrane, {0.f, 28.55f, terrace}, {80.228f, 0.35f, 81.388f});
    parts.add(membrane, {0.f, 29.711f, attic}, {60.97f, 2.317f, 54.656f});

    for (auto side: sides)
    {
        for (auto unit = -4; unit <= 4; ++unit)
            parts.add(roofSteel,
                      {7.062f * (float) unit, 31.55f, attic + 19.979f * side},
                      {5.634f, 1.6f, 4.952f});

        parts.add(limestone,
                  {side * 56.611f, 28.684f, -122.39f},
                  {0.449f, 0.604f, 210.567f});
        parts.add(
            limestone, {side * 38.87f, 28.671f, -58.88f}, {0.415f, 0.584f, 74.847f});
    }

    for (auto outwards: {-96.42f, -21.29f})
        parts.add(limestone, {0.f, 28.671f, outwards}, {77.442f, 0.591f, 0.415f});

    parts.add(limestone, {0.f, 28.677f, -227.512f}, {113.331f, 0.599f, 0.414f});
}

// Four pillows of glass, each in two slopes, and a flat strip behind them.
void addTrainHallRoof(Parts& parts)
{
    constexpr auto vaultPitch = 18.12f;
    constexpr auto vaultMiddle = -51.116f;
    constexpr auto springing = 20.341f;
    constexpr auto shoulder = springing + 5.2f;

    parts.addBlock(windowIron,
                   2.f * halfCourt + 0.2f,
                   {courtBack - 0.1f, courtFront + 0.1f},
                   {foot, springing + 0.02f});
    parts.add(vaultGlass, {0.f, 20.36f, -87.97f}, {72.262f, 0.266f, 12.416f});

    for (auto place: {-1.5f, -0.5f, 0.5f, 1.5f})
    {
        auto across = vaultPitch * place;
        parts.solids.add(
            {.shape = hip({{across, springing, vaultMiddle}, 18.08f, 57.676f},
                          shoulder - springing,
                          {10.8f, 40.f}),
             .colour = vaultGlass});
        parts.solids.add(
            {.shape = hip(
                 {{across, shoulder, vaultMiddle}, 10.8f, 40.f}, 2.49f, {2.f, 18.f}),
             .colour = vaultGlass});
    }
}

void addSteps(Parts& parts)
{
    constexpr auto numTreads = 31;
    constexpr auto width = 86.61f;
    constexpr auto cheek = 43.681f;
    constexpr auto numCheekSteps = 8;
    constexpr auto cheekStep = stepsEnd / (float) numCheekSteps;

    parts.addBlock(limestone, 2.f * halfPodium, {-7.02f, 0.f}, {foot, podiumTop});

    for (auto tread = 0; tread < numTreads; ++tread)
    {
        auto top = podiumTop * (float) (numTreads - tread) / (float) numTreads;
        auto end = stepsEnd * (float) (tread + 1) / (float) numTreads;
        parts.addBlock(limestone, width, {-0.1f, end}, {foot, top});
    }

    for (auto side: sides)
    {
        parts.addBlock(
            limestone, 0.982f, {-5.25f, 0.f}, {foot, 7.17f}, side * cheek);

        for (auto step = 0; step < numCheekSteps; ++step)
        {
            auto share = (float) (numCheekSteps - step) / (float) numCheekSteps;
            auto top = 1.18f + podiumTop * share;
            auto end = cheekStep * (float) (step + 1);

            parts.addBlock(
                limestone, 0.977f, {-0.1f, end}, {foot, top}, side * cheek);
        }
    }
}

// Windows behind the columns, and in the attic above them.
void addPorch(Parts& parts)
{
    constexpr auto between = numColumns / 2 - 1;

    for (auto index = -between; index <= between; ++index)
    {
        auto across = columnPitch * (float) index;
        parts.add(
            windowGlass, {across, 14.028f, porchWall}, {3.136f, 15.501f, 0.1f});
        parts.add(windowGlass, {across, 26.472f, 0.796f}, {2.314f, 2.538f, 0.109f});

        for (auto height: {8.708f, 10.818f, 12.928f, 15.038f, 16.943f, 18.514f})
            parts.add(bronze, {across, height, -6.76f}, {3.233f, 0.118f, 0.165f});
    }

    parts.addBlock(limestone, 87.98f, {friezeBack, 0.717f}, {22.094f, 28.425f});

    constexpr auto courses = std::array {Course {22.268f, 0.424f, 0.847f},
                                         Course {22.811f, 0.209f, 0.923f},
                                         Course {24.232f, 0.162f, 0.845f},
                                         Course {24.55f, 0.238f, 1.042f},
                                         Course {24.761f, 0.187f, 1.175f},
                                         Course {28.43f, 0.341f, 0.925f}};
    parts.addCourses(117.555f, 0.744f, courses);
}

void addPavilion(Parts& parts, float middle)
{
    constexpr auto width = pavilionWidth;
    constexpr auto springing = 14.29f;
    constexpr auto archRadius = 2.771f;
    constexpr auto windowFoot = 5.9f;

    auto addTo = [&](SrgbColour colour, Vec3 at, const Vec3& size)
    {
        at.x += middle;
        parts.add(colour, at, size);
    };

    parts.addBlock(
        limestone, width, {pavilionBack, pavilionFront}, {foot, 29.202f}, middle);

    for (auto step = 0; step < 4; ++step)
    {
        auto index = (float) step;
        addTo(limestone,
              {0.f, 29.397f + 0.412f * index, -8.43f},
              {15.427f - 2.274f * index, 0.421f, 16.439f - 2.233f * index});
    }

    for (auto height: {5.052f, 5.487f, 21.994f, 29.124f})
        addTo(limestone, {0.f, height, 0.677f}, {15.902f, 0.317f, 0.724f});

    for (auto window: {-1.f, 0.f, 1.f})
        addTo(
            windowGlass, {1.844f * window, 18.911f, 0.56f}, {1.421f, 4.41f, 0.218f});

    auto addArch = [&](SrgbColour colour, float frame, float proud)
    {
        auto radius = archRadius + frame;
        parts.solids.add(
            {.shape = archedPanel({.across = middle,
                                   .foot = windowFoot,
                                   .width = 2.f * radius,
                                   .height = springing + radius - windowFoot,
                                   .wall = pavilionFront,
                                   .proud = proud}),
             .colour = colour});
    };

    addArch(shadedStone, 0.23f, 0.3f);
    addArch(windowGlass, 0.f, 0.36f);

    for (auto bar: {-2.f, -1.f, 0.f, 1.f, 2.f})
        addTo(bronze, {1.197f * bar, 10.183f, 0.98f}, {0.065f, 8.299f, 0.132f});

    for (auto height: {7.732f, 10.892f, 13.885f})
        addTo(windowIron, {0.f, height, 0.99f}, {5.54f, 0.103f, 0.162f});

    addTo(darkDoor, {0.f, 1.89f, 0.7f}, {9.77f, 5.78f, 0.459f});

    for (auto side: sides)
    {
        addTo(
            limestone, {side * 7.053f, 14.177f, 0.702f}, {0.661f, 28.341f, 0.516f});
        addTo(limestone, {side * 5.6f, 12.816f, 0.702f}, {0.786f, 14.971f, 0.516f});
    }
}

SolidGroup colonnade()
{
    constexpr auto top = 22.32f;
    constexpr auto outwards = -1.473f;

    // A little thicker in the middle, between a round base and a flared capital.
    auto column = Lathe {.profile = {{6.55f, 1.067f},
                                     {6.86f, 1.114f},
                                     {7.05f, 0.95f},
                                     {7.137f, 0.857f},
                                     {10.881f, 0.872f},
                                     {20.567f, 0.764f},
                                     {20.567f, 0.927f},
                                     {21.2f, 0.93f},
                                     {21.8f, 1.12f},
                                     {21.99f, 1.13f}},
                         .sides = 16};

    auto group = SolidGroup {
        .solids = {{.shape = box({0.f, 6.361f, 0.f}, {2.292f, 0.422f, 2.422f}),
                    .colour = limestone},
                   {.shape = std::move(column), .colour = limestone},
                   {.shape = box({0.f, top - 0.169f, 0.f}, {2.345f, 0.343f, 2.291f}),
                    .colour = limestone}}};

    for (auto index = 0; index < numColumns; ++index)
    {
        auto fromMiddle = (float) index - (float) (numColumns - 1) * 0.5f;
        group.places.add({{columnPitch * fromMiddle, outwards}, 0.f});
    }

    return group;
}

// Tall windows between pilasters.
eacp::Vector<Solid> elevation(float length, int numBays)
{
    constexpr auto courses = std::array {Course {4.88f, 0.211f, 0.584f},
                                         Course {5.45f, 0.394f, 0.684f},
                                         Course {21.824f, 0.32f, 0.758f},
                                         Course {22.331f, 0.279f, 0.752f},
                                         Course {24.177f, 0.271f, 0.745f},
                                         Course {24.664f, 0.458f, 0.981f},
                                         Course {28.618f, 0.614f, 0.526f}};
    constexpr auto proud = 0.f;

    auto parts = Parts {};
    auto pitch = length / (float) numBays;

    for (auto bay = 0; bay < numBays; ++bay)
    {
        auto middle = ((float) bay - (float) (numBays - 1) * 0.5f) * pitch;
        auto pilaster = middle + pitch * 0.5f;

        parts.add(darkDoor, {middle, 2.693f, proud}, {pitch * 0.6f, 2.735f, 0.12f});
        parts.add(
            windowGlass, {middle, 13.715f, proud}, {pitch * 0.647f, 15.475f, 0.1f});
        parts.add(
            windowGlass, {middle, 26.454f, proud}, {pitch * 0.468f, 2.513f, 0.1f});

        for (auto height: {10.318f, 15.652f})
            parts.add(windowIron,
                      {middle, height, 0.05f},
                      {pitch * 0.66f, 0.175f, 0.156f});

        auto isAtTheCorner = bay + 1 == numBays;

        if (!isAtTheCorner)
            parts.add(
                limestone, {pilaster, 13.73f, 0.182f}, {0.958f, 17.53f, 0.676f});
    }

    parts.addCourses(length, 0.134f, courses);
    return std::move(parts.solids);
}

eacp::Vector<Solid> frontAndRoofs()
{
    auto parts = Parts {};
    addBody(parts);
    addRoof(parts);
    addTrainHallRoof(parts);
    addSteps(parts);
    addPorch(parts);

    for (auto side: sides)
        addPavilion(parts, side * pavilionMiddle);

    return std::move(parts.solids);
}

eacp::Vector<SolidGroup> columnsAndSides()
{
    constexpr auto quarterTurn = eacp::Maths::halfPi;
    constexpr auto sideMiddle = -122.394f;

    return {colonnade(),
            {.places = {{{halfWidth, sideMiddle}, quarterTurn},
                        {{-halfWidth, sideMiddle}, -quarterTurn}},
             .solids = elevation(210.973f, 37)},
            {.places = {{{0.f, back}, eacp::Maths::pi}},
             .solids = elevation(113.764f, 19)}};
}

eacp::Vector<World::Ring> streetWalls()
{
    constexpr auto side = halfWidth + elevationReach;

    auto walls = eacp::Vector<World::Ring> {
        Towers::block(-side, back - elevationReach, side, porchWall),
        Towers::block(-halfPodium - 0.4f, porchWall, halfPodium + 0.4f, stepsEnd)};

    for (auto end: sides)
        walls.add(Towers::centredBlock(
            {end * pavilionMiddle, (pavilionBack + pavilionFront) * 0.5f + 0.2f},
            pavilionWidth + 0.21f,
            pavilionFront - pavilionBack + 0.4f));

    return walls;
}
} // namespace
} // namespace Farley

// Its z points at Eighth Avenue, and its x uptown.
Landmark farley()
{
    auto landmark = Landmark {};
    landmark.name = "James A. Farley Building";
    landmark.bins = {1084820};
    landmark.frame = onPennSite({{-123.45f, -0.65f}, eacp::Maths::halfPi});
    landmark.solids = Farley::frontAndRoofs();
    landmark.solidGroups = Farley::columnsAndSides();
    landmark.streetWalls = Farley::streetWalls();

    return landmark;
}
} // namespace blendiny::Landmarks
