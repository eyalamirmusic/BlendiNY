#include "Guggenheim.h"
#include "TierStack.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks::Guggenheim
{
namespace
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using World::PointXZ;

// The plan, heights and colours are from districts/guggenheim.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto loggiaFoot = 3.93f;
constexpr auto loggiaTop = 9.11f;
constexpr auto shopsTop = 3.9f;

constexpr auto cornerCentre = PointXZ {19.96f, 10.97f};
constexpr auto southEnd = 4.44f;

// Round the corner at the south end, from the front to the side.
void addCornerTo(World::Ring& ring, float radius, int numEdges)
{
    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto turn =
            std::numbers::pi_v<float> * 0.5f * (float) edge / (float) numEdges;
        ring.add({cornerCentre.x + radius * std::sin(turn),
                  cornerCentre.z + radius * std::cos(turn)});
    }
}

Solid prism(World::Ring plan, float bottom, float top, SrgbColour colour)
{
    auto ring = Towers::wound(std::move(plan));

    return {.shape =
                Frustum {.bottom = bottom, .top = top, .lower = ring, .upper = ring},
            .colour = colour};
}

// The white wall over the entrance, which sweeps out round the south corner.
Solid ribbon()
{
    constexpr auto thickness = 0.55f;
    auto front = World::Ring {{-22.17f, 15.21f},
                              {-11.13f, 15.36f},
                              {-1.85f, 15.436f},
                              {0.29f, 15.57f},
                              {2.22f, 15.813f},
                              {5.5f, 16.38f},
                              {10.1f, 17.43f},
                              {15.9f, 18.25f}};
    addCornerTo(front, 8.11f, 20);
    front.add({28.07f, southEnd});

    auto wall = Sweep {.section = {{loggiaFoot, -thickness},
                                   {loggiaFoot, 0.f},
                                   {loggiaTop, 0.f},
                                   {loggiaTop, -thickness}}};

    for (auto index = 0; index < front.size(); ++index)
    {
        auto before = front[std::max(index - 1, 0)];
        auto after = front[std::min(index + 1, front.size() - 1)];
        auto length = std::hypot(after.x - before.x, after.z - before.z);

        wall.path.add({.at = {front[index].x, 0.f, front[index].z},
                       .upwards = {0.f, 1.f, 0.f},
                       .outwards = {(before.z - after.z) / length,
                                    0.f,
                                    (after.x - before.x) / length}});
    }

    return {std::move(wall), plaster};
}

// What the ribbon goes round, closed.
void addFloors(eacp::Vector<Solid>& solids)
{
    constexpr auto foot = loggiaFoot - 0.05f;
    constexpr auto roof = loggiaTop - 0.09f;
    constexpr auto roofing = SrgbColour {0xbb, 0xbd, 0xb1};

    auto south = World::Ring {{1.5f, 4.5f}, {1.5f, 15.1f}, {10.1f, 17.1f}};
    addCornerTo(south, 7.86f, 12);
    south.add({27.82f, 4.5f});

    auto north =
        World::Ring {{-22.f, 14.9f}, {1.6f, 15.1f}, {1.6f, 5.f}, {-22.f, 5.f}};

    for (auto& plan: {north, south})
    {
        solids.add(prism(plan, foot, roof - 0.1f, cream));
        solids.add(prism(plan, roof - 0.1f, roof, roofing));
    }
}

void addShops(eacp::Vector<Solid>& solids)
{
    addBlocks(solids,
              {{{-17.27f, foundation, 5.2f}, {3.6f, shopsTop, 13.85f}, glass},
               {{17.4f, foundation, 4.6f}, {27.25f, shopsTop, 14.285f}, glass},
               {{-16.335f, foundation, 13.8f}, {-4.845f, 1.24f, 14.245f}, plaster},
               {{26.965f, foundation, 4.955f}, {28.575f, shopsTop, 6.645f}, plaster},
               {{26.875f, foundation, -0.4f}, {30.605f, 4.455f, 4.98f}, cream}});

    constexpr auto mullion = 0.119f;

    auto addFrontMullion = [&](float across, float wall)
    {
        addBlocks(solids,
                  {{{across - mullion * 0.5f, 0.f, wall - 0.05f},
                    {across + mullion * 0.5f, shopsTop, wall + 0.12f},
                    metal}});
    };

    for (auto index = 0; index < 9; ++index)
        addFrontMullion(-16.14f + 1.415f * (float) index, 13.85f);

    for (auto across: {-3.79f, -2.808f, 0.568f, 1.82f, 3.1f})
        addFrontMullion(across, 13.85f);

    addBlocks(solids,
              {{{-2.95f, 3.195f, 13.8f}, {0.67f, 3.285f, 14.03f}, metal},
               {{-5.f, 0.522f, 13.8f}, {3.6f, 0.78f, 13.95f}, metal}});

    for (auto index = 0; index < 5; ++index)
    {
        addFrontMullion(20.78f + 1.37f * (float) index, 14.285f);

        auto along = 7.22f + 1.6f * (float) index;
        addBlocks(solids,
                  {{{27.2f, 0.f, along - mullion * 0.5f},
                    {27.37f, shopsTop, along + mullion * 0.5f},
                    metal}});
    }
}

void addEntranceSteps(eacp::Vector<Solid>& solids)
{
    constexpr auto landing = 0.522f;
    constexpr auto west = -7.71f;
    constexpr auto east = 4.16f;
    constexpr auto front = 15.16f;
    constexpr auto numSteps = 3;
    constexpr auto riser = 0.1603f;
    constexpr auto tread = 0.6733f;
    constexpr auto granite = SrgbColour {0xb9, 0xb3, 0xa8};

    addBlocks(solids, {{{west, foundation, 13.f}, {east, landing, front}, granite}});

    for (auto step = 0; step < numSteps; ++step)
        addBlocks(solids,
                  {{{west, foundation, front + tread * (float) step - 0.1f},
                    {east,
                     landing - riser * ((float) step + 0.5f),
                     front + tread * (float) (step + 1)},
                    granite}});

    for (auto across: {-7.37f, 3.87f})
    {
        auto addBar = [&](const Vec3& from, const Vec3& to)
        { solids.add({Beam {from, to, 0.08f}, metal}); };

        addBar({across, 0.3f, 15.03f}, {across, 1.47f, 15.03f});
        addBar({across, 0.f, 17.1f}, {across, 1.03f, 17.1f});
        addBar({across, 1.45f, 15.f}, {across, 0.99f, 17.13f});
    }
}
} // namespace

void addLoggia(Landmark& landmark)
{
    auto& solids = landmark.solids;
    solids.add(ribbon());
    addFloors(solids);
    addShops(solids);
    addEntranceSteps(solids);

    constexpr auto columnRadius = 0.79f;
    constexpr auto column = PointXZ {19.97f, 16.25f};

    landmark.solidGroups.add(
        {.places = {{column}},
         .solids = {{Lathe {.profile = {{foundation, columnRadius},
                                        {loggiaFoot + 0.1f, columnRadius}},
                            .sides = 24},
                     plaster}}});

    landmark.streetWalls.add({Towers::block(-17.27f, 5.f, 3.6f, 14.245f),
                              Towers::block(-7.71f, 13.f, 4.16f, 17.18f),
                              Towers::block(17.4f, 4.6f, 27.37f, 14.4f),
                              Towers::block(26.875f, -0.4f, 30.605f, 4.98f),
                              Towers::block(26.875f, 4.98f, 28.575f, 6.645f),
                              Towers::centredBlock(column, 1.4f, 1.4f)});
}
} // namespace blendiny::Landmarks::Guggenheim
