#include "PublicLibrary.h"

#include "TierStack.h"

#include <utility>

namespace blendiny::Landmarks::PublicLibrary
{
namespace
{
// The plan, heights and colours are from districts/library.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto archSpacing = 7.5f;
constexpr auto archRadius = 2.584f;
constexpr auto springing = 12.652f;
constexpr auto porchFront = 43.378f;
constexpr auto wallBehindPorch = 37.806f;

// One stretch of a vault, between two depths.
Solid vaultRing(float back, float front, Shapes::SrgbColour colour)
{
    auto wall = Archway {.left = -archSpacing * 0.5f,
                         .right = archSpacing * 0.5f,
                         .foot = mainFloor - 0.05f,
                         .top = 16.8f,
                         .curve = {},
                         .back = back,
                         .front = front};
    auto outline = archedPanel({.foot = wall.foot,
                                .width = archRadius * 2.f,
                                .height = springing + archRadius - wall.foot,
                                .steps = 24})
                       .outline;

    for (auto corner = outline.size() - 1; corner > 1; --corner)
        wall.curve.add(outline[corner]);

    return {.shape = std::move(wall), .colour = colour};
}

// The door and the window over it, in the wall behind a vault.
void addEntrance(eacp::Vector<Solid>& solids)
{
    constexpr auto pale = Shapes::SrgbColour {0xe4, 0xdf, 0xd3};
    constexpr auto windowFoot = 8.7f;

    auto window = Panel {.foot = windowFoot,
                         .width = 4.19f,
                         .height = 14.877f - windowFoot,
                         .wall = wallBehindPorch,
                         .proud = 0.12f,
                         .rise = 2.156f};
    auto frame = window;
    frame.width += 0.36f;
    frame.height += 0.19f;
    frame.proud = 0.07f;

    solids.add({.shape = archedPanel(frame), .colour = shadow});
    solids.add({.shape = archedPanel(window), .colour = glass});

    addBlocks(solids,
              {{{0.f, 12.72f, 37.95f}, {4.19f, 0.12f, 0.16f}, bronze},
               {{0.f, 10.6f, 37.95f}, {4.19f, 0.09f, 0.14f}, bronze},
               {{-0.75f, 11.75f, 37.95f}, {0.09f, 6.02f, 0.15f}, bronze},
               {{0.75f, 11.75f, 37.95f}, {0.09f, 6.02f, 0.15f}, bronze},
               {{0.f, 6.2f, 37.85f}, {3.137f, 3.25f, 0.3f}, bronze},
               {{-0.78f, 6.25f, 37.97f}, {1.2f, 2.6f, 0.12f}, glass},
               {{0.78f, 6.25f, 37.97f}, {1.2f, 2.6f, 0.12f}, glass},
               {{-1.77f, 6.2f, 38.012f}, {0.373f, 3.25f, 0.635f}, chalk},
               {{1.77f, 6.2f, 38.012f}, {0.373f, 3.25f, 0.635f}, chalk},
               {{0.f, 8.163f, 38.087f}, {4.027f, 0.798f, 0.859f}, mist},
               {{0.f, 8.52f, 38.3f}, {4.535f, 0.15f, 1.3f}, white}});
    solids.add({.shape = gable(
                    {{0.f, 8.59f, 38.25f}, 4.535f, 1.2f}, 0.95f, Ridge::outwards),
                .colour = pale});
}

void addLamp(eacp::Vector<Solid>& solids)
{
    constexpr auto ceiling = 15.3f;
    constexpr auto iron = Shapes::SrgbColour {0x39, 0x38, 0x32};
    constexpr auto amber = Shapes::SrgbColour {0xf0, 0xd8, 0xa8};

    solids.add({.shape = Lathe {.profile = {{10.36f, 0.168f},
                                            {10.56f, 0.46f},
                                            {10.99f, 0.587f},
                                            {11.3f, 0.559f},
                                            {11.56f, 0.178f}},
                                .sides = 12},
                .colour = amber});
    solids.add({.shape = Lathe {.profile = {{11.076f, 0.6f},
                                            {11.1f, 0.65f},
                                            {11.19f, 0.65f},
                                            {11.21f, 0.6f}},
                                .sides = 12},
                .colour = iron});
    solids.add({.shape = Beam {{0.f, 11.5f, 0.f}, {0.f, ceiling, 0.f}, 0.07f},
                .colour = iron});
}

void addVaults(Landmark& landmark)
{
    constexpr auto firstShade = Shapes::SrgbColour {0xb7, 0xac, 0x9e};
    constexpr auto secondShade = Shapes::SrgbColour {0x8f, 0x83, 0x78};
    constexpr auto thirdShade = Shapes::SrgbColour {0x65, 0x5b, 0x54};

    auto arches = SolidGroup {
        .places = {{{-archSpacing, 0.f}}, {{0.f, 0.f}}, {{archSpacing, 0.f}}}};
    auto& solids = arches.solids;

    solids.add(vaultRing(43.1f, porchFront, chalk));
    solids.add(vaultRing(42.098f, 43.1f, firstShade));
    solids.add(vaultRing(40.086f, 42.098f, secondShade));
    solids.add(vaultRing(37.5f, 40.086f, thirdShade));
    solids.add({.shape = mouldingAround(
                    {springing, springing, archRadius, 0.379f, porchFront, 0.169f}),
                .colour = mist});
    solids.add({.shape = mouldingAround(
                    {springing, springing, 2.923f, 0.19f, porchFront, 0.256f}),
                .colour = white});
    addBlocks(solids,
              {{{0.f, 15.4f, 43.612f}, {0.734f, 0.809f, 0.536f}, buff},
               {{0.f, 15.75f, 43.632f}, {0.843f, 0.227f, 0.777f}, white}});
    addEntrance(solids);
    landmark.solidGroups.add(std::move(arches));

    auto lamps = SolidGroup {};
    addLamp(lamps.solids);

    for (auto x: {-archSpacing, 0.f, archSpacing})
        lamps.places.add({.centre = {x, 41.212f}});

    landmark.solidGroups.add(std::move(lamps));
}

void addColumns(Landmark& landmark)
{
    auto columns = SolidGroup {};
    addColumn(columns.solids);

    for (auto side: {-1.f, 1.f})
        for (auto x: {2.934f, 4.55f, 10.851f})
            columns.places.add({.centre = {side * x, 43.342f}});

    landmark.solidGroups.add(std::move(columns));
}

// Before the attic, one over each column.
void addStatues(Landmark& landmark)
{
    constexpr auto rock = Shapes::SrgbColour {0xdf, 0xd7, 0xc9};
    constexpr auto foot = 20.94f;

    auto statues = SolidGroup {};
    auto& solids = statues.solids;

    solids.add(
        Towers::blockBetween({0.f, 0.f}, 0.973f, 0.914f, 20.f, foot + 0.225f, mist));
    solids.add({.shape = Lathe {.profile = {{foot + 0.161f, 0.42f},
                                            {foot + 0.682f, 0.392f},
                                            {foot + 1.88f, 0.28f},
                                            {foot + 2.391f, 0.35f},
                                            {foot + 2.56f, 0.21f},
                                            {foot + 2.72f, 0.14f},
                                            {foot + 2.86f, 0.23f},
                                            {foot + 3.05f, 0.28f},
                                            {foot + 3.28f, 0.21f},
                                            {foot + 3.39f, 0.05f}},
                                .sides = 11},
                .colour = rock});

    for (auto [from, to]: {std::pair {eacp::Maths::Vec3 {-0.27f, 2.43f, 0.f},
                                      eacp::Maths::Vec3 {-0.52f, 1.82f, 0.19f}},
                           std::pair {eacp::Maths::Vec3 {-0.52f, 1.82f, 0.19f},
                                      eacp::Maths::Vec3 {0.12f, 2.f, 0.3f}},
                           std::pair {eacp::Maths::Vec3 {0.27f, 2.42f, 0.f},
                                      eacp::Maths::Vec3 {0.53f, 2.08f, 0.11f}},
                           std::pair {eacp::Maths::Vec3 {0.53f, 2.08f, 0.11f},
                                      eacp::Maths::Vec3 {0.31f, 1.61f, 0.22f}}})
    {
        from.y += foot;
        to.y += foot;
        solids.add({.shape = Beam {from, to, 0.22f}, .colour = rock});
    }

    for (auto tablet: {-7.551f, 0.f, 7.551f})
        for (auto side: {-1.f, 1.f})
            statues.places.add({.centre = {tablet + side * 3.001f, 44.622f}});

    landmark.solidGroups.add(std::move(statues));
}

void addAttic(Landmark& landmark)
{
    constexpr auto inscription = Shapes::SrgbColour {0xdd, 0xd6, 0xc7};
    constexpr auto numDentils = 25;

    auto& solids = landmark.solids;
    addBlocks(solids,
              {{{0.f, 20.988f, 40.37f}, {29.557f, 8.647f, 7.77f}, mist},
               {{0.f, 24.76f, 36.65f}, {37.04f, 4.322f, 3.391f}, mist},
               {{0.f, 16.807f, 40.571f}, {30.f, 0.31f, 8.11f}, chalk},
               {{0.f, 17.376f, 40.571f}, {29.97f, 0.249f, 8.13f}, mist},
               {{0.f, 18.056f, 44.28f}, {21.72f, 1.02f, 0.1f}, inscription},
               {{0.f, 18.871f, 40.571f}, {30.f, 0.223f, 8.137f}, chalk},
               {{0.f, 19.637f, 40.571f}, {31.323f, 0.34f, 9.534f}, chalk},
               {{0.f, 19.962f, 40.571f}, {31.681f, 0.194f, 9.776f}, white},
               {{0.f, 25.222f, 40.571f}, {29.946f, 0.38f, 8.311f}, mist},
               {{0.f, 25.548f, 40.571f}, {30.122f, 0.193f, 8.627f}, chalk},
               {{0.f, 25.694f, 40.42f}, {29.441f, 0.149f, 8.336f}, buff}});

    for (auto dentil = -numDentils; dentil <= numDentils; ++dentil)
        addBlocks(solids,
                  {{{0.592f * (float) dentil, 19.24f, 44.612f},
                    {0.296f, 0.46f, 0.641f},
                    white}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{13.272f, 22.55f, 44.323f}, {2.704f, 5.f, 0.398f}, mist},
                   {{13.272f, 24.9f, 44.4f}, {2.837f, 0.437f, 0.6f}, chalk}},
                  side);

    for (auto x: {-7.551f, 0.f, 7.551f})
        addBlocks(solids,
                  {{{x, 22.646f, 44.296f}, {4.7f, 3.688f, 0.216f}, buff},
                   {{x, 22.646f, 44.35f}, {4.4f, 3.273f, 0.3f}, mist},
                   {{x, 21.031f, 44.4f}, {4.45f, 0.129f, 0.44f}, chalk},
                   {{x, 24.261f, 44.4f}, {4.45f, 0.129f, 0.44f}, chalk},
                   {{x, 22.8f, 44.36f}, {3.9f, 1.5f, 0.34f}, inscription}});
}
} // namespace

void addColumn(eacp::Vector<Solid>& solids)
{
    addBlocks(solids,
              {{{0.f, 5.5f, 0.f}, {1.419f, 1.78f, 1.595f}, mist},
               {{0.f, 6.357f, 0.f}, {1.597f, 0.244f, 1.681f}, mist},
               {{0.f, 16.593f, 0.f}, {1.426f, 0.316f, 1.448f}, white}});
    solids.add({.shape = Lathe {.profile = {{6.423f, 0.722f},
                                            {6.62f, 0.72f},
                                            {6.812f, 0.561f},
                                            {6.926f, 0.626f},
                                            {7.093f, 0.532f},
                                            {11.f, 0.51f},
                                            {15.59f, 0.464f},
                                            {15.701f, 0.514f},
                                            {15.837f, 0.483f},
                                            {16.1f, 0.62f},
                                            {16.453f, 0.679f}},
                                .sides = 12},
                .colour = chalk});
}

void addPortico(Landmark& landmark)
{
    constexpr auto platformBack = 37.f;
    constexpr auto platformFront = 46.41f;
    constexpr auto halfPlatform = 14.87f;

    auto platform =
        Towers::block(-halfPlatform, platformBack, halfPlatform, platformFront);

    auto& solids = landmark.solids;
    solids.add({.shape = Frustum {.bottom = belowTheSidewalks,
                                  .top = mainFloor,
                                  .lower = platform,
                                  .upper = platform},
                .colour = mist});
    solids.add(Towers::blockBetween(
        {0.f, 37.303f}, 29.7f, 1.006f, mainFloor - 0.1f, 24.96f, mist));

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{13.01f, 12.05f, 40.97f}, {3.63f, 15.53f, 6.53f}, mist},
                   {{13.041f, 5.9f, 41.703f}, {3.661f, 2.63f, 6.681f}, mist},
                   {{13.041f, 7.135f, 41.803f}, {3.823f, 0.289f, 6.942f}, chalk}},
                  side);

    addVaults(landmark);
    addColumns(landmark);
    addStatues(landmark);
    addAttic(landmark);
}
} // namespace blendiny::Landmarks::PublicLibrary
