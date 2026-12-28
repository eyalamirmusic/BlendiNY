#include "GrandCentral.h"

#include "LandmarkEntries.h"
#include "TierStack.h"

#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks
{
namespace GrandCentral
{
void addBarredWindow(eacp::Vector<Solid>& solids,
                     Slab::Corner middle,
                     Slab::Corner size,
                     int panesAcross,
                     int panesUp)
{
    auto [x, y] = middle;
    auto [width, height] = size;

    solids.add(
        {.shape = box({x, y, -0.02f}, {width, height, 0.14f}), .colour = glass});

    for (auto bar = 0; bar <= panesAcross; ++bar)
    {
        auto across = x + width * ((float) bar / (float) panesAcross - 0.5f);
        solids.add({.shape = box({across, y, 0.04f}, {0.1f, height + 0.1f, 0.16f}),
                    .colour = zinc});
    }

    for (auto bar = 0; bar <= panesUp; ++bar)
    {
        auto up = y + height * ((float) bar / (float) panesUp - 0.5f);
        solids.add({.shape = box({x, up, 0.05f}, {width + 0.1f, 0.1f, 0.18f}),
                    .colour = zinc});
    }
}

namespace
{
constexpr auto terraceBack = 41.f;

// Of the open hall under the terrace.
constexpr auto halfOpenHall = 10.f;

// The underside of the slab over it.
constexpr auto ceiling = 5.47f;

void addBlock(Landmark& landmark, const World::Ring& plan, float bottom, float top)
{
    constexpr auto limestoneTint = 17;

    auto& tier = landmark.tiers.create();
    tier.bottom = bottom;
    tier.top = top;
    tier.outline = plan;
    tier.faces.resize(plan.size());
    tier.look.type = Towers::olderOfficeWalls;
    tier.look.tint = limestoneTint;
    tier.roofColour = granite;
    Towers::makeBlank(tier, stone);

    if (bottom == 0.f)
        tier.groundStoreyHeight = top;
}

void addWalls(Landmark& landmark)
{
    constexpr auto halfHall = 43.85f;
    constexpr auto halfHallBase = 44.605f;
    constexpr auto hallBaseTop = 6.5f;
    constexpr auto behindTheArches = 40.4f;

    auto hallBase = Towers::block(-halfHallBase, hallBack, halfHallBase, hallFront);
    auto frontBase =
        Towers::block(-halfFrontBlock, hallFront, halfFrontBlock, terraceBack);

    addBlock(landmark, hallBase, 0.f, hallBaseTop);
    addBlock(landmark, frontBase, 0.f, terraceTop);
    addBlock(landmark,
             Towers::block(-halfHall, hallBack, halfHall, hallFront),
             hallBaseTop,
             hallTop);
    addBlock(
        landmark,
        Towers::block(-halfFrontBlock, hallFront, halfFrontBlock, behindTheArches),
        terraceTop,
        frontBlockTop);

    auto west =
        Towers::block(-halfFrontBlock, terraceBack, -halfOpenHall, terraceFront);
    auto east =
        Towers::block(halfOpenHall, terraceBack, halfFrontBlock, terraceFront);
    addBlock(landmark, west, 0.f, terraceTop);
    addBlock(landmark, east, 0.f, terraceTop);

    landmark.streetWalls = {hallBase, frontBase, west, east};
}

// Before a wall through the solids' axis.
void addShop(eacp::Vector<Solid>& solids, float across, float width)
{
    constexpr auto doorTop = 4.22f;
    constexpr auto numPanes = 4;
    auto opening = width - 0.84f;

    auto add = [&](float x,
                   float bottom,
                   float top,
                   const World::PointXZ& size,
                   auto colour)
    {
        solids.add({.shape = box({x, (bottom + top) * 0.5f, size.z * 0.5f - 0.05f},
                                 {size.x, top - bottom, size.z}),
                    .colour = colour});
    };

    add(across, belowTheSidewalks, doorTop, {opening, 0.1f}, glass);
    add(across, doorTop, 4.73f, {opening + 0.34f, 0.27f}, zinc);
    add(across, 4.76f, 4.88f, {opening + 0.48f, 0.43f}, iron);

    for (auto pane = 0; pane <= numPanes; ++pane)
        add(across + opening * ((float) pane / (float) numPanes - 0.5f),
            belowTheSidewalks,
            doorTop,
            {0.12f, 0.16f},
            iron);
}

SolidGroup shopsAlong(eacp::Vector<Frame> places, int numShops, float spacing)
{
    auto group = SolidGroup {.places = std::move(places)};

    for (auto shop = 0; shop < numShops; ++shop)
        addShop(group.solids,
                ((float) shop - (float) (numShops - 1) * 0.5f) * spacing,
                spacing);

    return group;
}

// The same place on the east and the west side, facing away from the building.
eacp::Vector<Frame> onBothSides(float across, float z)
{
    constexpr auto quarterTurn = std::numbers::pi_v<float> * 0.5f;
    return {{{across, z}, quarterTurn}, {{-across, z}, -quarterTurn}};
}

// The walls of the front block beside the hall.
void addReturns(Landmark& landmark)
{
    auto group = shopsAlong(onBothSides(halfFrontBlock, 31.78f), 2, 8.28f);

    for (auto across: {-4.14f, 4.14f})
        addBarredWindow(group.solids, {across, 17.22f}, {4.36f, 13.98f}, 5, 7);

    for (auto height: {5.69f, 8.72f, 25.28f, 27.63f, 30.2f})
        group.solids.add({.shape = box({0.f, height, 0.09f}, {17.14f, 0.38f, 0.72f}),
                          .colour = pale});

    landmark.solidGroups.add(std::move(group));
}

// The slab that joins the two wings of the terrace, on arches and six piers.
void addOpenHall(Landmark& landmark)
{
    constexpr auto pierAcross = 4.86f;
    constexpr auto pierWidth = 1.58f;
    constexpr auto pierDepth = 1.7f;
    constexpr auto betweenArches = 5.28f;

    auto hall = SolidGroup {.places = {{{0.f, terraceFront}}}};
    hall.solids.add(Towers::blockBetween({0.f, (terraceBack - terraceFront) * 0.5f},
                                         2.f * halfOpenHall,
                                         terraceFront - terraceBack,
                                         ceiling,
                                         terraceTop,
                                         granite));

    auto addArch = [&](float left, float right, const Arch& arch)
    {
        constexpr auto numSteps = 12;
        auto wall = Archway {.left = left,
                             .right = right,
                             .foot = arch.springing(),
                             .top = 5.85f,
                             .back = -0.4f,
                             .front = 0.2f};

        for (auto step = 0; step <= numSteps; ++step)
        {
            auto share = 2.f * (float) step / (float) numSteps - 1.f;
            auto [across, height] =
                arch.at(share * std::numbers::pi_v<float> * 0.5f);
            wall.curve.add({(left + right) * 0.5f + across, height});
        }

        hall.solids.add({.shape = std::move(wall), .colour = stone});
    };

    addArch(-betweenArches, betweenArches, {4.17f, 5.2f, 1.28f});
    addArch(betweenArches, halfOpenHall, {2.09f, 5.2f, 1.72f});
    addArch(-halfOpenHall, -betweenArches, {2.09f, 5.2f, 1.72f});
    landmark.solidGroups.add(std::move(hall));

    auto piers = SolidGroup {};
    piers.solids = {
        Towers::blockBetween({}, 1.38f, 1.4f, 1.f, ceiling, stone),
        Towers::blockBetween(
            {}, pierWidth, pierDepth, belowTheSidewalks, 1.16f, granite)};

    for (auto x: {-pierAcross, pierAcross})
        for (auto z: {43.75f, 50.26f, 56.77f})
        {
            piers.places.add(Frame {.centre = {x, z}});
            landmark.streetWalls.add(
                Towers::centredBlock({x, z}, pierWidth, pierDepth));
        }

    landmark.solidGroups.add(std::move(piers));

    auto doors = shopsAlong({{{0.f, terraceBack}}}, 2, 9.6f);
    landmark.solidGroups.add(std::move(doors));
}
} // namespace

void addStreetLevel(Landmark& landmark)
{
    constexpr auto shopSpacing = 8.25f;
    constexpr auto wingWidth = halfFrontBlock - halfOpenHall;
    constexpr auto wingMiddle = halfOpenHall + wingWidth * 0.5f;

    landmark.solidGroups.add(shopsAlong(onBothSides(44.605f, -10.f), 7, 9.49f));
    landmark.solidGroups.add(
        shopsAlong(onBothSides(halfFrontBlock, 49.1f), 3, 5.23f));

    auto wings =
        shopsAlong({{{-wingMiddle, terraceFront}}, {{wingMiddle, terraceFront}}},
                   4,
                   shopSpacing);
    wings.solids.add({.shape = box({0.f, 5.85f, 0.f}, {wingWidth, 0.29f, 0.69f}),
                      .colour = pale});
    landmark.solidGroups.add(std::move(wings));

    addReturns(landmark);
    addOpenHall(landmark);
}
} // namespace GrandCentral

Landmark grandCentral()
{
    auto landmark = Landmark {};
    landmark.name = "Grand Central Terminal";
    landmark.bins = {1035381};
    landmark.frame = {{-83.56f, -3912.32f}, 0.06275f};

    GrandCentral::addWalls(landmark);
    GrandCentral::addStreetLevel(landmark);
    GrandCentral::addFronts(landmark);
    GrandCentral::addRoof(landmark);
    GrandCentral::addClock(landmark);
    GrandCentral::addViaduct(landmark);

    return landmark;
}
} // namespace blendiny::Landmarks
