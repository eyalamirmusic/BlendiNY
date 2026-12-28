#include "Metropolitan.h"
#include "NaturalHistory.h"
#include "TierStack.h"

#include <eacp/Core/Maths/Constants.h>

#include <cmath>
#include <numbers>
#include <utility>

namespace blendiny::Landmarks::NaturalHistory
{
namespace
{
using eacp::Maths::Vec3;

// The plan, heights and colours are from districts/amnh.js in Blendi's Manhattan,
// MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The cube's panes are
// left open between their bars, which looks like clear glass.
constexpr auto cubeWidth = 44.509f;
constexpr auto cubeMiddle = -22.277f;
constexpr auto glassFoot = 7.132f;
constexpr auto glassTop = 36.088f;

constexpr auto steel = Shapes::SrgbColour {0x8b, 0x9c, 0x9e};
constexpr auto darkSteel = Shapes::SrgbColour {0x44, 0x52, 0x60};
constexpr auto paleSteel = Shapes::SrgbColour {0xc3, 0xc5, 0xc6};
constexpr auto darkInside = Shapes::SrgbColour {0x25, 0x30, 0x3a};

constexpr auto ballMiddle = Vec3 {0.f, 17.974f, -21.721f};
constexpr auto ballRadius = 13.259f;

// The cube's front on 81st Street faces its +z.
Frame cubePlace()
{
    return {{90.79f, 7.12f}, eacp::Maths::radians(90.f)};
}

struct Ball
{
    Vec3 middle {};
    float radius = 0.f;
    int sides = 16;
    int rows = 10;
    Shapes::SrgbColour top {};
    Shapes::SrgbColour bottom {};
};

Solid ballOf(const Ball& ball)
{
    using std::numbers::pi_v;
    auto loft = Loft {.pointsPerRow = ball.sides, .rowsAreRings = true};

    for (auto row = 0; row <= ball.rows; ++row)
    {
        auto rising = pi_v<float> * (float) row / (float) ball.rows;
        auto height = -std::cos(rising);
        auto share = (height + 1.f) * 0.5f;

        auto mixed = [&](std::uint8_t low, std::uint8_t high)
        { return (std::uint8_t) std::lerp((float) low, (float) high, share); };

        auto colour = Shapes::SrgbColour {mixed(ball.bottom.red, ball.top.red),
                                          mixed(ball.bottom.green, ball.top.green),
                                          mixed(ball.bottom.blue, ball.top.blue)};

        for (auto side = 0; side < ball.sides; ++side)
        {
            auto turn = 2.f * pi_v<float> * (float) side / (float) ball.sides;
            auto outwards = Vec3 {std::sin(turn) * std::sin(rising),
                                  height,
                                  std::cos(turn) * std::sin(rising)};
            loft.points.add({ball.middle + outwards * ball.radius, colour});
        }
    }

    return {.shape = std::move(loft), .colour = ball.top};
}

// Everything that is not glass, and what shows through it.
void addShell(eacp::Vector<Solid>& solids)
{
    constexpr auto baseTop = 7.031f;
    constexpr auto base = Shapes::SrgbColour {0x41, 0x4b, 0x50};
    constexpr auto roofEdge = Shapes::SrgbColour {0x77, 0x79, 0x7a};
    constexpr auto floor = Shapes::SrgbColour {0x99, 0x9c, 0x9a};

    Metropolitan::addBlocks(
        solids,
        {{{0.f, (baseTop + belowTheGround) * 0.5f, -22.518f},
          {44.288f, baseTop - belowTheGround, 44.974f},
          base},
         {{0.f, 7.094f, -22.781f}, {44.31f, 0.136f, 44.051f}, floor},
         {{0.f, 36.591f, -22.43f}, {44.591f, 0.527f, 44.837f}, roofEdge},
         {{0.f, 34.412f, -22.39f}, {34.541f, 3.747f, 37.281f}, {0x45, 0x48, 0x4b}},
         {{0.f, 21.04f, -44.599f}, {44.92f, 34.104f, 0.62f}, darkInside},

         // Before the gallery downtown of Columbus Avenue's corner.
         {{22.f, 17.1f, -22.3f}, {0.2f, 20.4f, 44.f}, darkInside}});

    for (auto index = -4; index <= 4; ++index)
    {
        auto x = 4.389f * (float) index;
        constexpr auto truss = Shapes::SrgbColour {0x69, 0x79, 0x84};

        Metropolitan::addBlocks(
            solids,
            {{{x, 34.671f, -22.371f}, {0.181f, 2.867f, 42.913f}, truss},
             {{x, 33.018f, -22.479f}, {0.278f, 0.175f, 42.929f}, paleSteel},
             {{0.f, 33.116f, x - 22.624f}, {43.194f, 0.147f, 0.176f}, truss}});
    }
}

void addGlassFrame(eacp::Vector<Solid>& solids)
{
    constexpr auto shine = Shapes::SrgbColour {0xc4, 0xd2, 0xcb};
    constexpr auto side = cubeWidth * 0.5f;
    constexpr auto middle = (glassFoot + glassTop) * 0.5f;
    constexpr auto height = glassTop - glassFoot + 0.216f;

    Metropolitan::addBlocks(
        solids,
        {{{0.f, 36.185f, -0.1f}, {44.7f, 0.26f, 0.7f}, darkSteel},
         {{0.f, 36.299f, 0.252f}, {44.7f, 0.116f, 0.132f}, shine},
         {{0.f, 7.115f, -0.11f}, {44.64f, 0.212f, 0.627f}, steel}});

    for (auto end: {-1.f, 1.f})
        Metropolitan::addBlocks(
            solids,
            {{{side - 0.05f, middle, -0.1f}, {0.24f, height, 0.3f}, steel},
             {{side - 0.05f, middle, -44.35f}, {0.24f, height, 0.3f}, steel},
             {{side - 0.1f, 36.185f, cubeMiddle}, {0.7f, 0.26f, 44.7f}, darkSteel},
             {{side - 0.1f, 7.115f, cubeMiddle}, {0.627f, 0.212f, 44.6f}, steel}},
            end);
}

// On three sides. The bars are thin enough to fade where a pixel holds several.
void addGlazing(Landmark& landmark)
{
    constexpr auto numColumns = 14;
    constexpr auto numRows = 19;
    constexpr auto rowHeight = 1.524f;
    constexpr auto beyondTheFrame = 0.05f;

    for (auto side: {-1.f, 0.f, 1.f})
    {
        auto pane = Frame {
            cubePlace().toWorld({side * 22.255f, side == 0.f ? 0.f : cubeMiddle}),
            eacp::Maths::radians(90.f + 90.f * side)};

        auto at = [&](float across, float height, float outwards)
        {
            auto [x, z] = pane.toWorld({across, outwards});
            return Vec3 {x, height, z};
        };

        auto addBar =
            [&](const Vec3& from, const Vec3& to, float thickness, auto colour)
        {
            landmark.thinBars.add({.from = from,
                                   .to = to,
                                   .thickness = thickness,
                                   .farThickness = {},
                                   .colour = colour,
                                   .isRound = false,
                                   .facing = at(0.f, 0.f, 1.f) - at(0.f, 0.f, 0.f)});
        };

        for (auto column = 1; column < numColumns; ++column)
        {
            auto across = cubeWidth * ((float) column / (float) numColumns - 0.5f);
            addBar(at(across, glassFoot, beyondTheFrame),
                   at(across, glassTop, beyondTheFrame),
                   0.06f,
                   darkSteel);
        }

        constexpr auto half = cubeWidth * 0.5f;

        for (auto row = 1; row < numRows; ++row)
        {
            auto height = glassFoot + rowHeight * (float) row;
            addBar(at(-half, height, beyondTheFrame),
                   at(half, height, beyondTheFrame),
                   0.06f,
                   darkSteel);

            if (row % 4 == 1)
                addBar(at(-half, height, -1.319f),
                       at(half, height, -1.319f),
                       0.1f,
                       steel);
        }
    }
}

// Three pairs of legs lean in to the lower half of the ball.
void addLegs(eacp::Vector<Solid>& solids)
{
    static constexpr auto numCorners = 8;

    auto ringAround = [](World::PointXZ centre, float radius)
    {
        auto ring = World::Ring {};

        for (auto corner = 0; corner < numCorners; ++corner)
        {
            auto turn =
                eacp::Maths::radians(360.f * (float) corner / (float) numCorners);
            ring.add({centre.x + radius * std::sin(turn),
                      centre.z + radius * std::cos(turn)});
        }

        return Towers::wound(ring);
    };

    for (auto pair = 0; pair < 3; ++pair)
        for (auto side: {-1.f, 1.f})
        {
            auto turn = eacp::Maths::radians(120.f * (float) pair) + 0.366f;

            auto placeAt = [&](float outwards, float across) -> World::PointXZ
            {
                return {std::sin(turn) * outwards + std::cos(turn) * across * side,
                        ballMiddle.z + std::cos(turn) * outwards
                            - std::sin(turn) * across * side};
            };

            auto foot = placeAt(11.758f, 3.927f);
            solids.add({.shape = Frustum {.bottom = 6.461f,
                                          .top = 12.323f,
                                          .lower = ringAround(foot, 0.689f),
                                          .upper = ringAround(
                                              placeAt(9.576f, 1.596f), 0.401f)},
                        .colour = paleSteel});
        }
}

// Winds once around the ball, up from the floor.
Solid ramp()
{
    constexpr auto numEdges = 32;
    constexpr auto inner = 12.919f;
    constexpr auto outer = 15.512f;
    constexpr auto depth = 0.384f;

    auto sweep = Sweep {
        .section = {{-depth, inner}, {-depth, outer}, {0.f, outer}, {0.f, inner}}};

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto share = (float) edge / (float) numEdges;
        auto turn = eacp::Maths::radians(360.f) * share - 0.342f;
        sweep.path.add({.at = {0.f, 7.401f + 6.451f * share, ballMiddle.z},
                        .upwards = {0.f, 1.f, 0.f},
                        .outwards = {std::sin(turn), 0.f, std::cos(turn)}});
    }

    return {.shape = std::move(sweep), .colour = {0xa0, 0xb5, 0xbe}};
}

void addExhibition(eacp::Vector<Solid>& solids)
{
    constexpr auto rail = Shapes::SrgbColour {0x63, 0x7e, 0x8d};
    constexpr auto edge = Shapes::SrgbColour {0xa0, 0xb5, 0xbe};

    solids.add(ballOf({.middle = ballMiddle,
                       .radius = ballRadius,
                       .sides = 44,
                       .rows = 22,
                       .top = {0xe2, 0xe9, 0xec},
                       .bottom = {0x7c, 0x92, 0xa0}}));
    addLegs(solids);
    solids.add(ramp());

    for (auto side: {-1.f, 1.f})
        Metropolitan::addBlocks(
            solids,
            {{{17.203f, 9.361f, -21.722f}, {3.391f, 0.546f, 34.471f}, rail},
             {{18.733f, 9.65f, -21.722f}, {0.178f, 0.18f, 34.394f}, edge}},
            side);

    Metropolitan::addBlocks(
        solids,
        {{{0.f, 9.361f, -4.489f}, {34.471f, 0.546f, 3.391f}, rail},
         {{0.f, 9.65f, -2.959f}, {34.394f, 0.18f, 0.178f}, edge}});

    struct Planet
    {
        Vec3 middle {};
        float radius = 0.f;
        Shapes::SrgbColour colour {};
    };

    for (auto& [middle, radius, colour]:
         {Planet {{-11.752f, 14.516f, -6.427f}, 1.491f, {0xd2, 0xac, 0x7c}},
          Planet {{-4.189f, 12.337f, -5.371f}, 1.228f, {0xcb, 0xb2, 0x74}},
          Planet {{3.782f, 14.972f, -5.274f}, 0.62f, {0x8d, 0xbe, 0xbd}},
          Planet {{10.38f, 12.226f, -4.671f}, 0.557f, {0x67, 0x88, 0xbc}}})
        solids.add(ballOf({.middle = middle,
                           .radius = radius,
                           .sides = 12,
                           .rows = 8,
                           .top = colour,
                           .bottom = colour}));
}

void addRoseEntrance(eacp::Vector<Solid>& solids)
{
    constexpr auto iron = Shapes::SrgbColour {0x38, 0x41, 0x47};
    constexpr auto numDoors = 9;

    Metropolitan::addBlocks(
        solids,
        {{{0.f, 4.148f, 0.074f}, {28.78f, 5.363f, 0.183f}, {0x1a, 0x22, 0x25}},
         {{0.f, 6.384f, 0.272f}, {44.747f, 1.225f, 1.784f}, iron},
         {{0.f, 7.003f, 0.75f}, {44.721f, 0.116f, 1.306f}, {0x6f, 0x78, 0x78}},
         {{0.f, 5.835f, 1.209f}, {44.552f, 0.057f, 0.099f}, {0xba, 0xbe, 0xbc}},
         {{0.f, 4.8f, 0.3f}, {25.f, 0.2f, 0.25f}, iron}});

    for (auto post = 0; post <= numDoors; ++post)
        Metropolitan::addBlocks(
            solids,
            {{{2.769f * ((float) post - 0.5f * (float) numDoors), 3.6f, 0.25f},
              {0.2f, 4.4f, 0.24f},
              {0xba, 0xbe, 0xbc}}});
}
} // namespace

void addRoseCenter(Landmark& landmark)
{
    auto group = SolidGroup {};
    group.places.add(cubePlace());

    addShell(group.solids);
    addGlassFrame(group.solids);
    addExhibition(group.solids);
    addRoseEntrance(group.solids);
    addGlazing(landmark);

    landmark.solidGroups.add(std::move(group));
    landmark.streetWalls.add(Towers::centredBlock({68.3f, 7.12f}, 44.98f, 44.5f));
}
} // namespace blendiny::Landmarks::NaturalHistory
