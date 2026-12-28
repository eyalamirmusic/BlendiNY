#include "FarBuildings.h"

#include "Rings.h"

#include <algorithm>
#include <cmath>

namespace blendiny::Shapes
{
namespace
{
constexpr auto darkGlassPaint = 5;
constexpr auto glassPaint = 4;
constexpr auto concretePaint = 3;

// Start and top are proportions of the building's height.
struct Tier
{
    float start = 0.f;
    float top = 1.f;
    float scale = 1.f;
    int paint = 0;
    World::PointXZ offset = {};
};

using Tiers = eacp::Vector<Tier>;

Tiers shiftedFloors(int paint)
{
    constexpr auto numTiers = 6;
    auto tiers = Tiers {};

    for (auto index = 0; index < numTiers; ++index)
    {
        auto offset = World::PointXZ {index % 2 != 0 ? 4.f : -4.f,
                                      index % 3 != 0 ? 2.f : -3.f};
        tiers.add({(float) index / numTiers,
                   (float) (index + 1) / numTiers,
                   1.f,
                   paint,
                   offset});
    }

    return tiers;
}

Tiers tiersOfForm(World::FarForm form, int paint)
{
    switch (form)
    {
        case World::FarForm::Podium:
            return {
                {0.f, 0.25f, 1.f, paint},
                {0.25f, 0.96f, 0.81f, paint},
                {0.96f, 1.f, 0.56f, paint == darkGlassPaint ? glassPaint : paint}};
        case World::FarForm::RoofPlant:
            return {{0.f, 0.948f, 1.f, paint}, {0.948f, 1.f, 0.46f, concretePaint}};
        case World::FarForm::SteppedTower:
            return {{0.f, 0.14f, 1.f, paint},
                    {0.14f, 0.73f, 0.66f, paint},
                    {0.73f, 0.91f, 0.55f, paint},
                    {0.91f, 0.976f, 0.46f, paint},
                    {0.976f, 1.f, 0.35f, paint}};
        case World::FarForm::WideBase:
            return {{0.f, 0.18f, 1.25f, paint},
                    {0.18f, 0.93f, 1.f, paint},
                    {0.93f, 0.971f, 0.83f, paint},
                    {0.971f, 1.f, 0.56f, paint}};
        case World::FarForm::ShiftedFloors:
            return shiftedFloors(paint);
        case World::FarForm::Plain:
            break;
    }

    return {{0.f, 1.f, 1.f, paint}};
}

World::Ring rectangleAround(World::PointXZ centre,
                            const World::FarBuilding& building,
                            float scale)
{
    auto cosine = std::cos(building.rotation);
    auto sine = std::sin(building.rotation);
    auto halfWidth = building.width * scale * 0.5f;
    auto halfDepth = building.depth * scale * 0.5f;

    auto toWorld = [&](float x, float z)
    {
        return World::PointXZ {centre.x + x * cosine + z * sine,
                               centre.z - x * sine + z * cosine};
    };

    return {toWorld(-halfWidth, halfDepth),
            toWorld(halfWidth, halfDepth),
            toWorld(halfWidth, -halfDepth),
            toWorld(-halfWidth, -halfDepth)};
}

Prism prismAbove(World::Ring outline, float bottom, float top)
{
    auto prism = Prism {};
    prism.bottom = bottom;
    prism.top = top;

    if (twiceSignedArea(outline) > 0.0)
    {
        std::ranges::reverse(outline);
        prism.outlineWinding = Winding::reversed;
    }

    prism.outline = std::move(outline);
    return prism;
}
} // namespace

eacp::Vector<FarTier> tiersOf(const World::FarBuilding& building)
{
    constexpr auto overlap = 1.f;
    auto tiers = eacp::Vector<FarTier> {};

    for (auto& tier: tiersOfForm(building.form, building.paint))
    {
        auto isLowest = tier.start == 0.f;
        auto bottom = isLowest
                          ? 0.f
                          : building.ground + building.height * tier.start - overlap;
        auto top = building.ground + building.height * tier.top;
        auto centre = World::PointXZ {building.position.x + tier.offset.x,
                                      building.position.z + tier.offset.z};

        tiers.add(
            {prismAbove(rectangleAround(centre, building, tier.scale), bottom, top),
             tier.paint});
    }

    return tiers;
}

Prism prismOf(const World::WaterfrontBlock& block)
{
    return prismAbove(block.outline, block.bottom, block.top);
}
} // namespace blendiny::Shapes
