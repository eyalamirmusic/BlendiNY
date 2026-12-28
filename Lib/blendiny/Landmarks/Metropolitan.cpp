#include "Metropolitan.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

namespace blendiny::Landmarks
{
namespace Metropolitan
{
void addBlocks(eacp::Vector<Solid>& solids,
               std::initializer_list<Block> blocks,
               float side)
{
    for (auto [middle, size, colour]: blocks)
    {
        middle.x *= side;
        solids.add({.shape = box(middle, size), .colour = colour});
    }
}

void addRear(Landmark& landmark)
{
    constexpr auto limestoneTint = 17;
    constexpr auto top = 12.74f;
    constexpr auto roof = Shapes::SrgbColour {0xb5, 0xac, 0x9b};

    // Its straight side towards Fifth Avenue is hidden in the wings.
    auto outline =
        World::Ring {{144.66f, 60.f},     {144.67f, 49.5f},    {147.13f, 49.51f},
                     {147.37f, -12.99f},  {154.54f, -12.95f},  {154.56f, -19.27f},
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
                     {-140.02f, 60.f}};
    landmark.streetWalls.add(outline);

    auto& tier = landmark.tiers.create();
    tier.top = top;
    tier.groundStoreyHeight = top;
    tier.outline = Towers::wound(outline);
    tier.faces.resize(outline.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = roof;
    Towers::makeBlank(tier, stone);

    addBlocks(landmark.solids,
              {{{0.f, 13.76f, 0.42f}, {105.4f, 2.1f, 99.18f}, roof},
               {{0.f, 16.68f, 27.88f}, {62.85f, 8.45f, 29.2f}, stone},
               {{0.f, 21.09f, 27.88f}, {64.21f, 0.58f, 30.43f}, lead},
               {{0.f, 15.5f, -21.87f}, {32.54f, 2.3f, 39.72f}, lead},
               {{0.f, 13.24f, -50.22f}, {93.15f, 2.42f, 3.8f}, cream}});

    for (auto side: {-1.f, 1.f})
        addBlocks(landmark.solids,
                  {{{120.f, 14.79f, 18.22f}, {53.18f, 5.42f, 60.06f}, pale},
                   {{120.f, 17.68f, 18.22f}, {54.26f, 0.43f, 60.87f}, lead},
                   {{66.81f, 14.94f, 28.99f}, {37.15f, 5.71f, 20.93f}, stone},
                   {{69.26f, 18.17f, 29.26f}, {38.5f, 0.86f, 21.47f}, lead},
                   {{114.61f, 13.57f, -49.44f}, {51.47f, 2.24f, 49.97f}, roof},
                   {{114.38f, 15.08f, -50.07f}, {49.58f, 1.22f, 47.85f}, lead}},
                  side);
}
} // namespace Metropolitan

Landmark metropolitanMuseum()
{
    auto landmark = Landmark {};
    landmark.name = "The Metropolitan Museum of Art";
    landmark.bins = {1083810};
    landmark.frame = {{-711.28f, -7038.06f}, 1.63354f};

    Metropolitan::addRear(landmark);

    for (auto side: {-1.f, 1.f})
        Metropolitan::addWings(landmark, side);

    Metropolitan::addPavilion(landmark);
    Metropolitan::addPlaza(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
