#include "NaturalHistory.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <utility>

namespace blendiny::Landmarks
{
namespace NaturalHistory
{
void addWalls(Landmark& landmark,
              const Plan& plan,
              float top,
              Shapes::SrgbColour colour)
{
    auto [middle, width, depth] = plan;
    landmark.solids.add(
        Towers::blockBetween(middle, width, depth, belowTheGround, top, colour));
    landmark.streetWalls.add(Towers::centredBlock(middle, width, depth));
}

void addRoof(Landmark& landmark, const Roof& roof)
{
    auto& [plan, foot, rise, topShare, colour] = roof;
    auto [middle, width, depth] = plan;

    landmark.solids.add({.shape = hip({{middle.x, foot, middle.z}, width, depth},
                                      rise,
                                      {width * topShare, depth * topShare}),
                         .colour = colour});
}

void addBox(eacp::Vector<Solid>& solids,
            const eacp::Maths::Vec3& middle,
            const eacp::Maths::Vec3& size,
            Shapes::SrgbColour colour)
{
    solids.add({.shape = box(middle, size), .colour = colour});
}

void addWindow(eacp::Vector<Solid>& solids, const Window& window)
{
    constexpr auto frameWidth = 0.17f;
    constexpr auto frameProud = 0.1f;
    constexpr auto glassProud = 0.13f;

    auto& [middle, width, height, hasArch, frame] = window;
    auto [x, y, wall] = middle;
    auto foot = y - height * 0.5f;
    auto outerWidth = width + 2.f * frameWidth;

    if (hasArch)
        solids.add({.shape = archedPanel({.across = x,
                                          .foot = foot,
                                          .width = outerWidth,
                                          .height = height + outerWidth * 0.5f,
                                          .wall = wall,
                                          .proud = frameProud,
                                          .rise = {},
                                          .steps = 8}),
                    .colour = frame});
    else
        addBox(solids,
               {x, y + frameWidth * 0.5f, wall},
               {outerWidth, height + frameWidth, 2.f * frameProud},
               frame);

    addBox(solids, middle, {width, height, 2.f * glassProud}, glass);
    addBox(solids,
           {x, y + height * 0.15f, wall},
           {width, 0.13f, 2.f * glassProud + 0.08f},
           bronze);
    addBox(solids,
           {x, foot - 0.077f, wall + 0.124f},
           {width + 0.396f, 0.155f, 0.35f},
           frame);
}

void addPlainWindow(eacp::Vector<Solid>& solids,
                    const eacp::Maths::Vec3& middle,
                    float width,
                    float height,
                    Shapes::SrgbColour frame,
                    Shapes::SrgbColour sill)
{
    auto [x, y, wall] = middle;

    addBox(
        solids, {x, y + 0.08f, wall}, {width + 0.42f, height + 0.4f, 0.24f}, frame);
    addBox(solids, middle, {width, height, 0.32f}, glass);
    addBox(solids,
           {x, y - height * 0.5f - 0.15f, wall + 0.2f},
           {width + 0.474f, 0.219f, 0.55f},
           sill);
}

namespace
{
constexpr auto gravel = Shapes::SrgbColour {0x89, 0x84, 0x84};

// Of the galleries inside the block, which only show from above and the courts.
void addGalleries(Landmark& landmark)
{
    constexpr auto brick = Shapes::SrgbColour {0x90, 0x6d, 0x5e};
    constexpr auto darkBrick = Shapes::SrgbColour {0x84, 0x68, 0x5e};
    constexpr auto paleBrick = Shapes::SrgbColour {0xa9, 0x99, 0x87};
    constexpr auto northBrick = Shapes::SrgbColour {0x88, 0x71, 0x69};
    constexpr auto stairBrick = Shapes::SrgbColour {0x94, 0x65, 0x51};

    auto addGallery =
        [&](const Plan& plan, float top, Shapes::SrgbColour colour, bool hasGravel)
    {
        addWalls(landmark, plan, top, colour);

        if (hasGravel)
            addBox(landmark.solids,
                   {plan.middle.x, top + 0.185f, plan.middle.z},
                   {plan.width + 0.2f, 0.442f, plan.depth + 0.2f},
                   gravel);
    };

    addGallery({{-5.f, 28.11f}, 98.621f, 85.015f}, 26.709f, brick, true);
    addGallery({{-8.06f, 62.47f}, 131.021f, 24.87f}, 24.36f, darkBrick, true);
    addGallery({{-29.583f, -51.61f}, 48.568f, 89.656f}, 28.433f, sandstone, true);
    addGallery({{18.28f, -41.f}, 48.6f, 53.875f}, 30.14f, paleBrick, false);
    // Ends at the glass cube, which it reaches into in the original.
    addGallery({{64.58f, -39.7f}, 51.86f, 49.4f}, 26.941f, northBrick, true);
    addGallery({{69.36f, -64.83f}, 35.72f, 6.89f}, 31.72f, stairBrick, false);

    addRoof(landmark,
            {.plan = {{-24.41f, 12.53f}, 32.19f, 63.29f},
             .foot = 26.709f,
             .rise = 8.52f,
             .topShare = 0.47f,
             .colour = {0x64, 0x4c, 0x45}});
    addRoof(landmark,
            {.plan = {{18.926f, 36.73f}, 23.64f, 53.48f},
             .foot = 26.709f,
             .rise = 6.4f,
             .topShare = 0.48f,
             .colour = {0x67, 0x6b, 0x6b}});
}

// Of the sandstone gallery downtown of the Gilder Center. The brick wall uptown of
// it has none.
void addColumbusWindows(Landmark& landmark)
{
    constexpr auto wall = -96.438f;

    auto group = SolidGroup {};
    group.places.add({{-30.31f, wall}, eacp::Maths::radians(180.f)});

    for (auto column = -5; column <= 5; ++column)
        for (auto row = 0; row < 4; ++row)
            addPlainWindow(
                group.solids,
                {4.093f * (float) column, 7.2f + 5.48f * (float) row, 0.f},
                2.21f,
                3.144f,
                redStone,
                redStone);

    landmark.solidGroups.add(std::move(group));
}

// Joins the Rose Center and the gallery beside it to the rest, behind the cube and
// not inside it.
void addJoiningBlocks(Landmark& landmark)
{
    addWalls(landmark, {{45.15f, 27.f}, 2.3f, 83.f}, 22.f, granite);
    addWalls(landmark, {{49.2f, 48.85f}, 10.4f, 39.3f}, 22.f, granite);
}
} // namespace
} // namespace NaturalHistory

Landmark naturalHistoryMuseum()
{
    auto landmark = Landmark {};
    landmark.name = "American Museum of Natural History";
    landmark.bins = {1083846, 1090575};
    landmark.frame = {{-1569.021f, -6715.051f}, 1.63354f};

    NaturalHistory::addSouthFront(landmark);
    NaturalHistory::addSouthPorch(landmark);
    NaturalHistory::addGalleries(landmark);
    NaturalHistory::addColumbusWindows(landmark);
    NaturalHistory::addParkWings(landmark);
    NaturalHistory::addRooseveltMemorial(landmark);
    NaturalHistory::addForecourt(landmark);
    NaturalHistory::addJoiningBlocks(landmark);
    NaturalHistory::addRoseCenter(landmark);
    NaturalHistory::addGilderCenter(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
