#include "Metropolitan.h"

#include "TierStack.h"

namespace blendiny::Landmarks::Metropolitan
{
namespace
{
// The plan, heights and colours are from districts/met.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto roofGravel = Shapes::SrgbColour {0xb5, 0xac, 0x9b};
constexpr auto galleryRoof = 12.74f;

void addGalleries(Landmark& landmark)
{
    constexpr auto limestoneTint = 17;

    auto dendurFront = World::Ring {{144.67f, 49.5f}, {147.13f, 49.51f}};
    auto aroundDendur = World::Ring {
        {144.67f, 49.5f}, {114.f, 49.5f}, {114.f, -10.9f}, {147.36f, -10.9f}};

    // The straight side towards Fifth Avenue is hidden in the wings.
    auto everythingElse =
        World::Ring {{147.37f, -12.99f},  {154.54f, -12.95f},  {154.56f, -19.27f},
                     {140.42f, -19.3f},   {140.64f, -73.41f},  {138.32f, -75.92f},
                     {91.18f, -76.11f},   {88.89f, -73.53f},   {88.81f, -51.36f},
                     {53.48f, -51.51f},   {15.6f, -52.3f},     {15.62f, -58.4f},
                     {19.25f, -62.84f},   {28.27f, -62.8f},    {28.31f, -72.19f},
                     {5.3f, -95.08f},     {-5.31f, -95.13f},   {-28.32f, -71.52f},
                     {-28.35f, -62.74f},  {-19.61f, -62.7f},   {-15.49f, -58.45f},
                     {-15.51f, -52.06f},  {-51.42f, -53.13f},  {-89.62f, -53.28f},
                     {-89.54f, -74.88f},  {-141.16f, -75.09f}, {-141.37f, -18.92f},
                     {-145.15f, -20.84f}, {-153.01f, -20.88f}, {-153.04f, -14.37f},
                     {-146.06f, -14.3f},  {-146.28f, 48.82f},  {-140.01f, 48.85f},
                     {-140.02f, 60.f},    {144.66f, 60.f}};

    auto outlineWith = [&](World::Ring outline)
    {
        for (auto corner: everythingElse)
            outline.add(corner);

        return outline;
    };

    landmark.streetWalls.add(outlineWith(dendurFront));

    auto& tier = landmark.tiers.create();
    tier.top = galleryRoof;
    tier.groundStoreyHeight = galleryRoof;
    tier.outline = Towers::wound(outlineWith(aroundDendur));
    tier.faces.resize(tier.outline.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = roofGravel;
    Towers::makeBlank(tier, stone);
}

void addCentralRoofs(Landmark& landmark)
{
    constexpr auto monitor = Shapes::SrgbColour {0x55, 0x55, 0x4e};
    constexpr auto lanternRib = Shapes::SrgbColour {0xb3, 0xb0, 0x9f};

    auto& solids = landmark.solids;
    addBlocks(solids,
              {{{0.f, 13.76f, 0.42f}, {105.4f, 2.1f, 99.18f}, roofGravel},
               {{0.f, 16.68f, 27.88f}, {62.85f, 8.45f, 29.2f}, stone},
               {{0.f, 21.09f, 27.88f}, {64.21f, 0.58f, 30.43f}, lead},
               {{0.f, 15.5f, -21.87f}, {32.54f, 2.3f, 39.72f}, lead},
               {{0.f, 13.24f, -50.22f}, {93.15f, 2.42f, 3.8f}, cream}});

    for (auto rib = -3; rib <= 3; ++rib)
        addBlocks(solids,
                  {{{2.92f * (float) rib, 16.69f, -21.87f},
                    {0.15f, 0.12f, 38.15f},
                    lanternRib}});

    for (auto side: {-1.f, 1.f})
        addBlocks(solids,
                  {{{24.11f, 14.98f, -18.72f}, {13.74f, 0.53f, 20.13f}, monitor},
                   {{26.33f, 13.78f, -43.45f}, {21.18f, 3.24f, 4.15f}, stone},
                   {{12.17f, 16.88f, -21.8f}, {0.54f, 0.98f, 39.88f}, trim},
                   {{66.81f, 14.94f, 28.99f}, {37.15f, 5.71f, 20.93f}, stone},
                   {{69.26f, 18.17f, 29.26f}, {38.5f, 0.86f, 21.47f}, lead}},
                  side);

    for (auto index = 0; index < 4; ++index)
        addSkylight(landmark,
                    {.foot = {56.f + 9.41f * (float) index, 13.36f, -32.82f},
                     .width = 9.1f,
                     .depth = 22.46f,
                     .rise = 1.46f,
                     .numPanes = 5});

    addSkylight(landmark,
                {.foot = {-54.48f, 13.44f, -22.32f},
                 .width = 12.9f,
                 .depth = 49.4f,
                 .rise = 2.f,
                 .numPanes = 12});
}

void addPlant(eacp::Vector<Solid>& solids)
{
    constexpr auto casing = Shapes::SrgbColour {0x86, 0x86, 0x84};
    constexpr auto lid = Shapes::SrgbColour {0xad, 0xac, 0xa2};
    constexpr auto lowest = 0.7f;
    constexpr auto tallest = 1.9f;

    for (auto side: {-1.f, 1.f})
    {
        for (auto row = 0; row < 3; ++row)
            for (auto column = 0; column < 3; ++column)
            {
                auto x = 64.9f + 8.74f * (float) column;
                auto z = 3.5f - 5.15f * (float) row;
                auto step = (float) ((row * 2 + column) % 4) / 3.f;
                auto height = lowest + (tallest - lowest) * step;
                auto top = galleryRoof + height;

                addBlocks(
                    solids,
                    {{{x, top - height * 0.5f, z}, {5.77f, height, 3.78f}, casing},
                     {{x, top + 0.07f, z}, {5.93f, 0.18f, 3.92f}, lid}},
                    side);
            }

        for (auto index = 0; index < 8; ++index)
            addBlocks(solids,
                      {{{5.f + 5.9f * (float) index, 14.92f, -51.1f},
                        {3.38f, 1.03f, 1.6f},
                        lead}},
                      side);
    }
}

void addDowntownSkylights(Landmark& landmark)
{
    addBlocks(landmark.solids,
              {{{-120.f, 14.79f, 18.22f}, {53.18f, 5.42f, 60.06f}, pale},
               {{-120.f, 17.68f, 18.22f}, {54.26f, 0.43f, 60.87f}, lead}});

    for (auto index = -2; index <= 2; ++index)
        addSkylight(landmark,
                    {.foot = {-120.f + 9.86f * (float) index, 18.01f, 18.22f},
                     .width = 9.68f,
                     .depth = 56.79f,
                     .rise = 1.14f,
                     .numPanes = 11});
}

// The American Wing's glass wall is uptown of the Lehman Wing.
void addWingsTowardsThePark(Landmark& landmark)
{
    constexpr auto membrane = Shapes::SrgbColour {0x73, 0x77, 0x61};
    constexpr auto paving = Shapes::SrgbColour {0x95, 0x8f, 0x7e};
    constexpr auto kerb = Shapes::SrgbColour {0x8c, 0x8b, 0x7a};

    auto& solids = landmark.solids;

    for (auto side: {-1.f, 1.f})
    {
        addBlocks(solids,
                  {{{114.61f, 13.57f, -49.44f}, {51.47f, 2.24f, 49.97f}, roofGravel},
                   {{114.38f, 15.08f, -50.07f}, {49.58f, 1.22f, 47.85f}, lead}},
                  side);

        for (auto index = 0; index < 4; ++index)
            addBlocks(solids,
                      {{{95.51f + 12.78f * (float) index, 15.82f, -50.13f},
                        {0.59f, 0.24f, 47.04f},
                        trim}},
                      side);
    }

    addBlocks(solids,
              {{{-114.4f, 16.16f, -51.67f}, {35.f, 0.95f, 34.42f}, membrane},
               {{-114.4f, 16.7f, -51.52f}, {28.45f, 0.2f, 25.63f}, paving},
               {{-131.1f, 16.93f, -51.72f}, {0.61f, 1.17f, 35.78f}, kerb},
               {{-97.7f, 16.93f, -51.72f}, {0.61f, 1.17f, 35.78f}, kerb},
               {{115.08f, 15.84f, -59.52f}, {46.3f, 0.42f, 25.74f}, slate},
               {{114.4f, 7.01f, -76.f}, {45.83f, 12.37f, 0.5f}, glass}});

    constexpr auto glassFront = -76.25f;
    constexpr auto outwards = eacp::Maths::Vec3 {0.f, 0.f, -1.f};
    constexpr auto upwards = eacp::Maths::Vec3 {0.f, 1.f, 0.f};

    for (auto index = 0; index < 20; ++index)
    {
        auto x = 92.6f + 2.37f * (float) index;
        addGlazingBar(
            landmark, {x, 16.05f, -72.3f}, {x, 16.05f, -46.7f}, 0.24f, upwards);
    }

    for (auto index = -9; index <= 9; ++index)
    {
        auto x = 114.4f + 2.38f * (float) index;
        addGlazingBar(landmark,
                      {x, 0.8f, glassFront},
                      {x, 13.2f, glassFront},
                      0.15f,
                      outwards);
    }

    for (auto height: {1.64f, 5.52f, 9.39f, 13.15f})
        addBlocks(solids,
                  {{{114.4f, height, glassFront}, {45.9f, 0.15f, 0.41f}, lead}});
}

// Pointing along the museum's axes.
World::Ring diamond(World::PointXZ middle, float radius)
{
    auto [x, z] = middle;
    return {{x, z + radius}, {x + radius, z}, {x, z - radius}, {x - radius, z}};
}

void addLehmanPyramid(eacp::Vector<Solid>& solids)
{
    constexpr auto paleGlass = Shapes::SrgbColour {0x93, 0xa1, 0xa3};
    constexpr auto middle = World::PointXZ {-0.8f, -68.65f};
    constexpr auto terrace = 13.375f;
    constexpr auto apex = 18.84f;
    constexpr auto terraceRadius = 25.07f;
    constexpr auto pyramidRadius = 11.54f;
    constexpr auto hipThickness = 0.256f;

    auto rim = diamond(middle, terraceRadius);
    auto foot = diamond(middle, pyramidRadius);

    solids.add(
        {.shape =
             Frustum {.bottom = 12.645f, .top = terrace, .lower = rim, .upper = rim},
         .colour = slate});
    solids.add({.shape = Frustum {.bottom = terrace,
                                  .top = apex,
                                  .lower = foot,
                                  .upper = diamond(middle, 0.f)},
                .colour = paleGlass});

    for (auto [x, z]: foot)
        solids.add({.shape = Beam {.from = {x, terrace, z},
                                   .to = {middle.x, apex, middle.z},
                                   .thickness = hipThickness},
                    .colour = lead});
}

void addAvenueRoofs(Landmark& landmark)
{
    constexpr auto pavilionRoof = Shapes::SrgbColour {0x75, 0x79, 0x73};
    constexpr auto wingRoof = Shapes::SrgbColour {0x62, 0x6d, 0x70};

    addBlocks(landmark.solids,
              {{{0.f, 26.91f, 67.32f}, {36.89f, 0.46f, 20.23f}, pavilionRoof}});

    for (auto index = -1; index <= 1; ++index)
        addSkylight(landmark,
                    {.foot = {10.32f * (float) index, 27.24f, 67.32f},
                     .width = 9.82f,
                     .depth = 18.16f,
                     .rise = 1.03f,
                     .numPanes = 8});

    for (auto side: {-1.f, 1.f})
    {
        addBlocks(landmark.solids,
                  {{{120.72f, 20.09f, 70.41f}, {33.12f, 1.13f, 25.22f}, cream},
                   {{120.72f, 20.73f, 70.41f}, {26.84f, 0.42f, 19.12f}, wingRoof},
                   {{120.72f, 19.91f, 87.29f}, {52.65f, 0.39f, 0.73f}, trim}},
                  side);
        addSkylight(landmark,
                    {.foot = {side * 120.72f, 21.16f, 70.41f},
                     .width = 22.71f,
                     .depth = 15.47f,
                     .rise = 1.93f,
                     .numPanes = 8});
    }
}
} // namespace

void addRear(Landmark& landmark)
{
    addGalleries(landmark);
    addCentralRoofs(landmark);
    addPlant(landmark.solids);
    addDowntownSkylights(landmark);
    addWingsTowardsThePark(landmark);
    addLehmanPyramid(landmark.solids);
    addAvenueRoofs(landmark);
}
} // namespace blendiny::Landmarks::Metropolitan
