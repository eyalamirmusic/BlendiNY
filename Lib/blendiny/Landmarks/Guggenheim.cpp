#include "Guggenheim.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace Guggenheim
{
World::Ring roundWall(World::PointXZ centre, float radius, int numEdges)
{
    auto ring = World::Ring {};

    for (auto edge = 0; edge < numEdges; ++edge)
    {
        auto turn =
            2.f * std::numbers::pi_v<float> * (float) edge / (float) numEdges;
        ring.add({centre.x + radius * std::cos(turn),
                  centre.z + radius * std::sin(turn)});
    }

    return Towers::wound(std::move(ring));
}

void addBlocks(eacp::Vector<Solid>& solids, std::initializer_list<Block> blocks)
{
    for (auto& [lowest, highest, colour]: blocks)
        solids.add({box((lowest + highest) * 0.5f, highest - lowest), colour});
}

constexpr auto towerWest = -30.38f;
constexpr auto towerEast = -0.24f;
constexpr auto towerNorth = -14.63f;
constexpr auto towerFoot = 27.15f;
constexpr auto towerTop = 41.92f;

// Its corner is cut out along the rotunda.
World::Ring towerBase()
{
    constexpr auto clearance = 19.29f;
    constexpr auto front = -3.5f;
    constexpr auto numEdges = 11;

    auto ring = World::Ring {{towerWest, front}, {towerWest, towerNorth}};

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto along =
            towerNorth + (front - towerNorth) * (float) edge / (float) numEdges;
        auto fromAxis = along - rotundaAxis.z;
        ring.add(
            {rotundaAxis.x - std::sqrt(clearance * clearance - fromAxis * fromAxis),
             along});
    }

    return ring;
}

void addStoneWalls(Landmark& landmark,
                   const World::Ring& plan,
                   float bottom,
                   float top)
{
    constexpr auto limestoneTint = 17;

    auto& tier = landmark.tiers.create();
    tier.bottom = bottom;
    tier.top = top;
    tier.groundStoreyHeight = bottom == 0.f ? top : 0.f;
    tier.outline = Towers::wound(plan);
    tier.faces.resize(plan.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = {0x92, 0x97, 0x92};
    Towers::makeBlank(tier, stone);
}

void addTowerWindows(eacp::Vector<Solid>& solids)
{
    constexpr auto pane = Shapes::SrgbColour {0x22, 0x28, 0x29};

    for (auto storey = 0; storey < 3; ++storey)
    {
        auto middle = 32.24f + 2.19f * (float) storey;
        addBlocks(solids,
                  {{{-24.71f, middle - 0.285f, -3.7f},
                    {-6.05f, middle + 0.285f, -3.54f},
                    pane},
                   {{-28.5f, middle - 0.35f, -14.7f},
                    {-17.5f, middle + 0.35f, -14.5f},
                    pane}});
    }

    for (auto storey = 0; storey < 4; ++storey)
    {
        auto middle = 12.32f + 5.94f * (float) storey;
        addBlocks(solids,
                  {{{-30.45f, middle - 0.33f, -11.81f},
                    {-30.2f, middle + 0.33f, -5.31f},
                    pane}});
    }
}

void addTower(Landmark& landmark)
{
    auto base = towerBase();
    auto shaft = Towers::block(towerWest, towerNorth, towerEast, -3.61f);
    addStoneWalls(landmark, base, 0.f, towerFoot);
    addStoneWalls(landmark, shaft, towerFoot, towerTop);
    landmark.streetWalls.add(base);

    auto& solids = landmark.solids;
    solids.add(Towers::soffit(shaft, towerFoot, stone));
    addTowerWindows(solids);

    constexpr auto coping = Shapes::SrgbColour {0xc9, 0xc6, 0xba};
    constexpr auto plant = Shapes::SrgbColour {0xa7, 0xa6, 0x9d};

    addBlocks(
        solids,
        {{{-30.565f, 41.6f, -14.8f}, {-0.055f, 41.94f, -3.44f}, coping},
         {{-27.475f, 41.9f, -12.6f}, {-16.245f, 43.105f, -6.42f}, plant},
         {{-30.55f, foundation, -12.325f}, {-30.33f, 4.56f, -6.235f}, darkSteel},
         {{-30.92f, 4.6f, -12.62f}, {-30.3f, 4.84f, -6.f}, darkSteel}});
}

// The stairs behind the rotunda and the low walls around its yard.
void addRear(Landmark& landmark)
{
    addBlocks(landmark.solids,
              {{{-0.52f, foundation, -19.47f}, {5.76f, 35.175f, -11.23f}, cream},
               {{5.7f, foundation, -19.515f}, {19.115f, 19.57f, -15.f}, cream},
               {{28.975f, foundation, -15.88f}, {30.445f, 18.03f, -0.35f}, plaster},
               {{23.18f, foundation, -15.77f}, {29.84f, 6.95f, -12.61f}, cream}});

    landmark.streetWalls.add({Towers::block(-0.52f, -19.515f, 19.115f, -11.23f),
                              Towers::block(18.f, -15.88f, 30.445f, -0.35f)});
}

// Between the tower and the small rotunda.
void addLink(Landmark& landmark)
{
    addBlocks(
        landmark.solids,
        {{{-22.84f, foundation, -3.55f}, {-5.48f, 13.77f, 4.285f}, stone},
         {{-18.35f, foundation, 0.15f}, {-6.93f, 15.99f, 6.57f}, plaster},
         {{-29.71f, 11.f, -0.065f}, {-13.97f, 13.46f, 15.325f}, plaster},
         {{-17.f, 13.825f, 0.785f}, {-10.28f, 14.175f, 10.235f}, cream},
         {{-17.34f, 9.47f, 0.565f}, {-10.58f, 9.77f, 10.075f}, cream},
         {{-29.87f, foundation, -3.55f}, {-28.75f, 4.71f, 3.2f}, glass},
         {{-30.285f, foundation, -3.6f}, {-28.215f, 0.895f, 3.055f}, plaster}});

    constexpr auto turretWidth = 4.2f;
    landmark.solidGroups.add(
        {.places = {{{-18.86f, 1.46f}, std::numbers::pi_v<float> * 0.25f}},
         .solids = {
             {box({0.f, 9.05f, 0.f}, {turretWidth, 19.3f, turretWidth}), plaster}}});

    landmark.streetWalls.add({Towers::block(-22.84f, -3.55f, -4.f, 6.57f),
                              Towers::block(-30.285f, -3.6f, -20.f, 3.2f)});
}
} // namespace Guggenheim

Landmark guggenheim()
{
    using namespace Guggenheim;

    auto landmark = Landmark {};
    landmark.name = "Guggenheim Museum";
    landmark.bins = {1046946};
    landmark.frame = {{-590.74f, -7580.6f}, -1.50805f};
    landmark.solidGroups = {rotunda(), smallRotunda()};
    landmark.streetWalls = {roundWall(rotundaAxis, rotundaGroundRadius, 48),
                            roundWall({-22.16f, 7.76f}, 6.25f, 24)};

    addTower(landmark);
    addLink(landmark);
    addRear(landmark);
    addLoggia(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
