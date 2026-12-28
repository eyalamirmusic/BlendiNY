#include <blendiny/Shapes/FarBuildings.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace nano;
using namespace blendiny;

namespace FarBuildingsTests
{
World::FarBuilding farBuilding(World::FarForm form)
{
    auto building = World::FarBuilding {};
    building.position = {2000.f, 500.f};
    building.ground = 10.f;
    building.height = 100.f;
    building.width = 40.f;
    building.depth = 20.f;
    building.paint = 5;
    building.form = form;
    return building;
}

bool isNear(float value, float expected)
{
    return std::abs(value - expected) <= 0.01f;
}

float widthOf(const Shapes::Prism& prism)
{
    auto [left, right] = std::ranges::minmax(prism.outline, {}, &World::PointXZ::x);
    return right.x - left.x;
}

// (-dz, dx) along each edge must point away from the middle.
bool facesOutwards(const World::Ring& ring, World::PointXZ middle)
{
    for (auto index = 0; index < ring.size(); ++index)
    {
        auto from = ring[index];
        auto to = ring[(index + 1) % ring.size()];
        auto outwards = (from.z - to.z) * (from.x - middle.x)
                        + (to.x - from.x) * (from.z - middle.z);

        if (outwards <= 0.f)
            return false;
    }

    return true;
}

auto tPlain = test("FarBuildings/aPlainBoxReachesDownToTheSea") = []
{
    auto tiers = Shapes::tiersOf(farBuilding(World::FarForm::Plain));

    check(tiers.size() == 1);
    auto& prism = tiers[0].prism;
    check(prism.bottom == 0.f);
    check(prism.top == 110.f);
    check(!prism.standsOnGround);
    check(isNear(widthOf(prism), 40.f));
    check(facesOutwards(prism.outline, {2000.f, 500.f}));
    check(tiers[0].paint == 5);
};

auto tRotation = test("FarBuildings/rotationTurnsXTowardsUptown") = []
{
    auto building = farBuilding(World::FarForm::Plain);
    building.rotation = std::numbers::pi_v<float> / 6.f;
    auto outline = Shapes::tiersOf(building)[0].prism.outline;

    // The middle of the box's own +x side.
    auto hasEastSide = false;

    for (auto index = 0; index < outline.size(); ++index)
    {
        auto from = outline[index];
        auto to = outline[(index + 1) % outline.size()];
        hasEastSide |= isNear((from.x + to.x) / 2.f, 2000.f + 20.f * 0.866025f)
                       && isNear((from.z + to.z) / 2.f, 500.f - 20.f * 0.5f);
    }

    check(hasEastSide);
};

auto tForms = test("FarBuildings/formsStackTiersThatOverlap") = []
{
    using enum World::FarForm;
    auto numTiers = [](World::FarForm form)
    { return Shapes::tiersOf(farBuilding(form)).size(); };

    check(numTiers(Podium) == 3);
    check(numTiers(RoofPlant) == 2);
    check(numTiers(SteppedTower) == 5);
    check(numTiers(WideBase) == 4);
    check(numTiers(ShiftedFloors) == 6);

    for (auto form: {Podium, RoofPlant, SteppedTower, WideBase, ShiftedFloors})
    {
        auto tiers = Shapes::tiersOf(farBuilding(form));
        check(tiers[0].prism.bottom == 0.f);
        check(isNear(tiers.back().prism.top, 110.f));

        for (auto index = 1; index < tiers.size(); ++index)
            check(
                isNear(tiers[index].prism.bottom, tiers[index - 1].prism.top - 1.f));
    }

    auto podium = Shapes::tiersOf(farBuilding(Podium));
    check(isNear(widthOf(podium[1].prism), 40.f * 0.81f));
    check(podium[1].paint == 5);
    check(podium[2].paint == 4);
    check(Shapes::tiersOf(farBuilding(RoofPlant))[1].paint == 3);
};

auto tWaterfront = test("FarBuildings/waterfrontOutlinesAreRewound") = []
{
    auto block = World::WaterfrontBlock {};
    block.outline = {{0.f, 0.f}, {10.f, 0.f}, {10.f, 10.f}, {0.f, 10.f}};
    block.bottom = -1.f;
    block.top = 9.f;

    auto forwards = Shapes::prismOf(block);
    std::ranges::reverse(block.outline);
    auto backwards = Shapes::prismOf(block);

    check(forwards.outlineWinding != backwards.outlineWinding);

    for (auto* prism: {&forwards, &backwards})
    {
        check(facesOutwards(prism->outline, {5.f, 5.f}));
        check(prism->bottom == -1.f);
        check(prism->top == 9.f);
        check(!prism->standsOnGround);
    }
};
} // namespace FarBuildingsTests
