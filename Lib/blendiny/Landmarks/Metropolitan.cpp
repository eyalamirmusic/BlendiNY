#include "Metropolitan.h"

#include "LandmarkEntries.h"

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

void addGlazingBar(Landmark& landmark,
                   const eacp::Maths::Vec3& from,
                   const eacp::Maths::Vec3& to,
                   float thickness,
                   const eacp::Maths::Vec3& facing)
{
    landmark.thinBars.add({.from = from,
                           .to = to,
                           .thickness = thickness,
                           .farThickness = 0.f,
                           .colour = lead,
                           .isRound = false,
                           .facing = facing});
}

void addSkylight(Landmark& landmark, const Skylight& skylight)
{
    constexpr auto curb = Shapes::SrgbColour {0x76, 0x7d, 0x79};
    constexpr auto ribThickness = 0.18f;

    auto [foot, width, depth, rise, numPanes] = skylight;
    auto [x, bottom, z] = foot;
    auto ridge = bottom + rise;

    landmark.solids.add({.shape = gable({foot, width, depth}, rise, Ridge::outwards),
                         .colour = slate});
    addBlocks(landmark.solids,
              {{{x, bottom - 0.3f, z}, {width + 0.83f, 0.62f, depth + 0.86f}, curb},
               {{x, ridge, z}, {0.31f, 0.2f, depth + 0.15f}, lead}});

    for (auto index = 0; index <= numPanes; ++index)
    {
        auto along = (float) index / (float) numPanes - 0.5f;
        auto ribZ = z + along * (depth - ribThickness);

        for (auto side: {-1.f, 1.f})
            addGlazingBar(landmark,
                          {x + side * width * 0.5f, bottom, ribZ},
                          {x, ridge, ribZ},
                          ribThickness,
                          {side * rise, width * 0.5f, 0.f});
    }
}
} // namespace Metropolitan

Landmark metropolitanMuseum()
{
    auto landmark = Landmark {};
    landmark.name = "The Metropolitan Museum of Art";
    landmark.bins = {1083810};
    landmark.frame = {{-711.28f, -7038.06f}, 1.63354f};

    Metropolitan::addRear(landmark);
    Metropolitan::addDendurHall(landmark);

    for (auto side: {-1.f, 1.f})
        Metropolitan::addWings(landmark, side);

    Metropolitan::addPavilion(landmark);
    Metropolitan::addPlaza(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
