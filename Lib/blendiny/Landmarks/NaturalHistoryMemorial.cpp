#include "Metropolitan.h"
#include "NaturalHistory.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

// The Theodore Roosevelt Memorial. In the groups below, x is towards uptown from its
// middle and z is as the museum's.
namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
using Metropolitan::addBlocks;

constexpr auto memorialBack = 75.115f;
constexpr auto archedWallFront = 102.12f;
constexpr auto halfArchedWall = 18.43f;

// Of the screen of glass and doors deep inside the arch.
constexpr auto screenWall = 96.25f;

constexpr auto vaultRadius = 6.99f;
constexpr auto archSprings = memorialFloor + 11.73f;

constexpr auto columnsAt = 103.673f;
constexpr auto columnsAcross = std::array {9.18f, 16.104f};

Slab upright(const Slab::Corner& middle, float radius, float back, float front)
{
    static constexpr auto smallRadius = 0.5f;
    auto numSides = radius > smallRadius ? 20 : 10;
    auto disc = Slab {.outline = {}, .back = back, .front = front};

    for (auto side = 0; side < numSides; ++side)
    {
        auto turn = eacp::Maths::radians(360.f * (float) side / (float) numSides);
        disc.outline.add({middle.across + radius * std::cos(turn),
                          middle.height + radius * std::sin(turn)});
    }

    return disc;
}

void addMemorialWalls(Landmark& landmark)
{
    constexpr auto width = 37.25f;
    constexpr auto depth = screenWall - memorialBack;
    constexpr auto roofFoot = memorialFloor + 31.12f;

    addWalls(landmark,
             {{memorialAxis, memorialBack + depth * 0.5f}, width, depth},
             memorialFloor + 30.6f,
             granite);

    for (auto side: {-1.f, 1.f})
        addWalls(landmark,
                 {{memorialAxis + side * 21.81f, 93.91f}, 6.802f, 14.32f},
                 memorialFloor + 27.12f,
                 granite);

    // Between the memorial and the wings on both sides.
    addWalls(landmark, {{memorialAxis, 84.5f}, 57.f, 20.f}, 27.f, granite);

    addBox(landmark.solids,
           {memorialAxis, memorialFloor + 30.8f, 86.f},
           {37.42f, 0.652f, 27.25f},
           {0x59, 0x54, 0x51});
    addRoof(landmark,
            {.plan = {{memorialAxis, 86.f}, 38.12f, 28.46f},
             .foot = roofFoot,
             .rise = 3.81f,
             .topShare = 0.42f,
             .colour = {0x6d, 0x5b, 0x54}});
}

void addArchedWall(eacp::Vector<Solid>& solids)
{
    auto wall = Archway {.left = -halfArchedWall,
                         .right = halfArchedWall,
                         .foot = belowTheGround,
                         .top = memorialFloor + 30.1f,
                         .curve = {},
                         .back = screenWall - 0.1f,
                         .front = archedWallFront};
    auto outline = archedPanel({.foot = memorialFloor,
                                .width = vaultRadius * 2.f,
                                .height = archSprings + vaultRadius - memorialFloor,
                                .rise = {},
                                .steps = 24})
                       .outline;

    for (auto corner = outline.size() - 1; corner > 1; --corner)
        wall.curve.add(outline[corner]);

    solids.add({.shape = std::move(wall), .colour = granite});

    auto addMoulding =
        [&](float radius, float width, float proud, Shapes::SrgbColour colour)
    {
        solids.add({.shape = mouldingAround({memorialFloor,
                                             archSprings,
                                             radius,
                                             width,
                                             archedWallFront,
                                             proud}),
                    .colour = colour});
    };

    addMoulding(vaultRadius - 0.09f, 0.34f, 0.22f, stone);
    addMoulding(vaultRadius + 0.24f, 0.23f, 0.37f, paleStone);

    // The ribs between the coffers of the vault.
    for (auto depth: {97.8f, 99.6f, 101.4f})
        solids.add({.shape = mouldingAround({archSprings,
                                             archSprings,
                                             vaultRadius - 0.13f,
                                             0.2f,
                                             depth,
                                             0.35f}),
                    .colour = stone});

    addBlocks(
        solids,
        {{{0.f, archSprings + 7.264f, 102.38f}, {1.1f, 1.054f, 0.63f}, granite},
         {{0.f, archSprings + 7.55f, 102.4f}, {1.243f, 0.2f, 0.8f}, paleStone}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{7.15f, archSprings, 99.52f}, {0.9f, 0.6f, 6.15f}, paleStone}},
                  side);
}

// The great window over the three doors.
void addScreen(eacp::Vector<Solid>& solids)
{
    constexpr auto marble = Shapes::SrgbColour {0x33, 0x52, 0x47};
    constexpr auto brass = Shapes::SrgbColour {0xac, 0x87, 0x56};
    constexpr auto glassFoot = memorialFloor + 4.5f;
    constexpr auto barsAt = 96.49f;

    addBlocks(solids,
              {{{0.f, memorialFloor * 0.5f + belowTheGround * 0.5f, 99.6f},
                {14.2f, memorialFloor - belowTheGround, 6.84f},
                stone}});

    solids.add(
        {.shape = archedPanel({.foot = memorialFloor,
                               .width = vaultRadius * 2.f + 0.1f,
                               .height = archSprings + vaultRadius - memorialFloor,
                               .wall = screenWall,
                               .proud = 0.14f,
                               .rise = {},
                               .steps = 16}),
         .colour = glass});

    for (auto bar = -7; bar <= 7; ++bar)
    {
        auto x = 0.807f * (float) bar;
        auto top = archSprings + std::sqrt(vaultRadius * vaultRadius - x * x);
        addBlocks(solids,
                  {{{x, (glassFoot + top) * 0.5f, barsAt},
                    {bar % 3 == 0 ? 0.149f : 0.087f, top - glassFoot, 0.183f},
                    bronze}});
    }

    for (auto bar = 1; bar < 12; ++bar)
    {
        auto y = memorialFloor + 4.7f + 1.197f * (float) bar;
        auto above = std::max(y - archSprings, 0.f);
        auto width = 2.f * std::sqrt(vaultRadius * vaultRadius - above * above);
        addBlocks(solids, {{{0.f, y, barsAt}, {width, 0.086f, 0.105f}, bronze}});
    }

    addBlocks(
        solids,
        {{{0.f, memorialFloor + 4.088f, 96.62f}, {14.1f, 0.876f, 1.07f}, marble},
         {{0.f, memorialFloor + 3.64f, 96.642f}, {14.1f, 0.139f, 1.342f}, brass},
         {{0.f, memorialFloor + 4.52f, 96.642f}, {14.1f, 0.139f, 1.342f}, brass}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{2.201f, memorialFloor + 1.81f, 96.651f},
                    {1.522f, 3.642f, 0.793f},
                    marble},
                   {{6.331f, memorialFloor + 1.81f, 96.651f},
                    {1.378f, 3.642f, 0.793f},
                    marble}},
                  side);

    for (auto door: {-4.41f, 0.f, 4.41f})
        addBlocks(
            solids,
            {{{door - 1.387f, memorialFloor + 1.8f, 96.7f},
              {0.142f, 3.6f, 1.f},
              brass},
             {{door, memorialFloor + 1.8f, 96.5f}, {0.142f, 3.6f, 0.4f}, brass},
             {{door + 1.387f, memorialFloor + 1.8f, 96.7f},
              {0.142f, 3.6f, 1.f},
              brass}});
}

void addEntablature(eacp::Vector<Solid>& solids)
{
    struct Band
    {
        float middle = 0.f;
        float height = 0.f;
        float depth = 0.f;
        Shapes::SrgbColour colour {};
    };

    for (auto [middle, height, depth, colour]:
         {Band {19.64f, 0.51f, 1.f, shadedStone},
          Band {20.21f, 0.703f, 1.66f, paleStone},
          Band {21.24f, 1.44f, 1.85f, granite},
          Band {22.12f, 0.365f, 2.84f, shadedStone},
          Band {22.58f, 0.651f, 3.19f, paleStone},
          Band {23.13f, 0.341f, 2.62f, stone},
          Band {29.92f, 0.412f, 1.13f, paleStone}})
        addBlocks(
            solids,
            {{{0.f, memorialFloor + middle, archedWallFront - 0.1f + depth * 0.415f},
              {36.72f, height, depth},
              colour}});

    // The attic's inscription, which is left blank.
    constexpr auto lettering = Shapes::SrgbColour {0xd4, 0xcb, 0xbe};
    addBlocks(solids,
              {{{0.f, memorialFloor + 27.19f, archedWallFront},
                {14.9f, 5.2f, 0.24f},
                stone},
               {{0.f, memorialFloor + 27.19f, archedWallFront},
                {14.5f, 4.8f, 0.34f},
                lettering}});
}

// Between and beside the columns, with a round relief above each window.
void addSideBays(eacp::Vector<Solid>& solids)
{
    constexpr auto window = 12.584f;
    constexpr auto relief = Shapes::SrgbColour {0xaa, 0x9d, 0x8e};

    for (auto side: {-1.f, 1.f})
    {
        auto x = side * window;
        addWindow(solids,
                  {{x, memorialFloor + 3.17f, archedWallFront},
                   3.279f,
                   4.638f,
                   false,
                   paleStone});
        solids.add({.shape = archedPanel({.across = x,
                                          .foot = memorialFloor + 5.85f,
                                          .width = 4.86f,
                                          .height = 1.1f,
                                          .wall = archedWallFront,
                                          .proud = 0.5f,
                                          .rise = 0.95f,
                                          .steps = 8}),
                    .colour = paleStone});
        addBlocks(solids,
                  {{{window, memorialFloor + 5.7f, 102.3f},
                    {4.59f, 0.3f, 0.95f},
                    granite}},
                  side);

        auto middle = Slab::Corner {x, memorialFloor + 11.72f};
        solids.add(
            {.shape = upright(middle, 1.688f, 102.f, 102.3f), .colour = paleStone});
        solids.add(
            {.shape = upright(middle, 1.45f, 102.05f, 102.36f), .colour = relief});

        for (auto storey = 0; storey < 3; ++storey)
            addWindow(solids,
                      {{side * 21.56f,
                        memorialFloor + 3.631f + 7.32f * (float) storey,
                        101.07f},
                       2.42f,
                       4.44f,
                       false,
                       granite});
    }
}

void addIonicColumn(eacp::Vector<Solid>& solids)
{
    constexpr auto floor = memorialFloor;

    addBlocks(solids,
              {{{0.f, floor - 0.65f, 0.f}, {3.802f, 2.13f, 3.739f}, granite},
               {{0.f, floor + 0.71f, 0.f}, {3.502f, 0.59f, 3.62f}, paleStone},
               {{0.f, floor + 19.268f, 0.f}, {3.197f, 0.299f, 2.842f}, paleStone},
               {{0.f, floor + 19.78f, 0.f}, {3.59f, 0.52f, 3.59f}, paleStone},
               {{0.f, floor + 21.08f, 0.f}, {3.317f, 2.14f, 3.317f}, stone},
               {{0.f, floor + 22.27f, 0.f}, {4.135f, 0.424f, 4.135f}, granite},
               {{0.f, floor + 22.83f, 0.f}, {4.56f, 0.676f, 4.56f}, paleStone},
               {{0.f, floor + 23.81f, 0.f}, {3.383f, 1.435f, 3.383f}, granite},
               {{0.f, floor + 24.63f, 0.f}, {3.51f, 0.194f, 3.51f}, shadedStone}});

    solids.add({.shape = Lathe {.profile = {{floor + 0.95f, 1.54f},
                                            {floor + 1.3f, 1.5f},
                                            {floor + 1.75f, 1.43f},
                                            {floor + 1.95f, 1.229f},
                                            {floor + 5.17f, 1.238f},
                                            {floor + 12.67f, 1.202f},
                                            {floor + 18.3f, 1.157f},
                                            {floor + 18.45f, 1.391f},
                                            {floor + 18.8f, 1.487f},
                                            {floor + 19.2f, 1.487f}},
                                .sides = 16},
                .colour = paleStone});

    for (auto side: {-1.f, 1.f})
    {
        auto middle = Slab::Corner {side * 1.3f, floor + 19.02f};
        solids.add(
            {.shape = upright(middle, 0.46f, -1.55f, 1.55f), .colour = granite});
        solids.add(
            {.shape = upright(middle, 0.2f, 1.5f, 1.66f), .colour = shadedStone});
    }
}

// An explorer, who stands on the entablature over a column.
void addExplorer(eacp::Vector<Solid>& solids)
{
    constexpr auto coat = Shapes::SrgbColour {0xbb, 0xb1, 0xa1};
    constexpr auto foot = memorialFloor + 24.72f;

    addBlocks(solids,
              {{{0.f, foot + 0.18f, 0.f}, {1.63f, 0.36f, 1.49f}, granite},
               {{0.f, foot + 1.5f, -0.3f}, {1.1f, 2.4f, 0.45f}, stone}});
    solids.add({.shape = Lathe {.profile = {{foot + 1.2f, 0.52f},
                                            {foot + 1.7f, 0.42f},
                                            {foot + 2.45f, 0.62f},
                                            {foot + 2.7f, 0.2f},
                                            {foot + 2.85f, 0.3f},
                                            {foot + 3.15f, 0.34f},
                                            {foot + 3.42f, 0.12f}},
                                .sides = 8},
                .colour = coat});

    auto addLimb = [&](eacp::Maths::Vec3 from, eacp::Maths::Vec3 to, float thickness)
    {
        from.y += foot;
        to.y += foot;
        solids.add({.shape = Beam {from, to, thickness}, .colour = coat});
    };

    addLimb({-0.34f, 0.3f, -0.1f}, {-0.23f, 1.6f, 0.f}, 0.4f);
    addLimb({0.34f, 0.3f, 0.2f}, {0.23f, 1.6f, 0.f}, 0.4f);
    addLimb({-0.58f, 2.5f, 0.f}, {-0.7f, 1.7f, 0.2f}, 0.27f);
    addLimb({-0.7f, 1.7f, 0.2f}, {-0.45f, 1.3f, 0.54f}, 0.25f);
    addLimb({0.58f, 2.5f, 0.f}, {0.74f, 1.8f, 0.2f}, 0.27f);
    addLimb({0.74f, 1.8f, 0.2f}, {0.6f, 2.35f, 0.56f}, 0.25f);
    addLimb({0.74f, 0.25f, 0.56f}, {0.6f, 2.95f, 0.56f}, 0.1f);
}

void addMemorialColumns(Landmark& landmark)
{
    auto columns = SolidGroup {};
    addIonicColumn(columns.solids);
    addExplorer(columns.solids);

    for (auto across: columnsAcross)
        for (auto side: {-1.f, 1.f})
            columns.places.add({{memorialAxis + side * across, columnsAt}, 0.f});

    landmark.solidGroups.add(std::move(columns));
}
} // namespace

void addRooseveltMemorial(Landmark& landmark)
{
    addMemorialWalls(landmark);

    auto front = SolidGroup {};
    front.places.add({{memorialAxis, 0.f}, 0.f});

    addArchedWall(front.solids);
    addScreen(front.solids);
    addEntablature(front.solids);
    addSideBays(front.solids);

    landmark.solidGroups.add(std::move(front));
    landmark.streetWalls.add(Towers::block(memorialAxis - halfArchedWall,
                                           screenWall - 0.1f,
                                           memorialAxis + halfArchedWall,
                                           archedWallFront));
    addMemorialColumns(landmark);
}
} // namespace blendiny::Landmarks::NaturalHistory
