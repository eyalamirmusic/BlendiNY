#include "Brooklyn.h"
#include "BrooklynRamps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

namespace blendiny::Bridges
{
// Ported from districts/brooklynApproach.js in Blendi's Manhattan, MIT License,
// Copyright (c) 2026 Blendi. See THIRD_PARTY.md. The city's data has the paving, the
// lawns and the trees.
namespace
{
constexpr auto plazaGround = 12.513f;
constexpr auto plazaKerb = SrgbColour {0x85, 0x74, 0x64};
constexpr auto plazaIron = SrgbColour {0x35, 0x37, 0x35};
constexpr auto plazaWood = SrgbColour {0x8a, 0x65, 0x45};
constexpr auto plazaHedge = SrgbColour {0x46, 0x58, 0x32};
constexpr auto onlyNearPlazaBars = 0.f;

struct PlazaFence
{
    BridgePoint from;
    BridgePoint to;
    float height = 1.f;
};

// A kerb with iron railings on it.
void addPlazaFence(Bridge& bridge, const PlazaFence& fence)
{
    constexpr auto longestPanel = 2.108f;
    constexpr auto picketSpacing = 0.3f;
    constexpr auto kerbHalfWidth = 0.1f;
    constexpr auto kerbTop = 0.126f;
    constexpr auto kerbDepth = 0.5f;
    constexpr auto lowerRail = 0.25f;

    auto [from, to, height] = fence;
    auto across = to.offset - from.offset;
    auto ahead = to.station - from.station;
    auto length = std::hypot(across, ahead);
    auto heading = std::atan2(across, ahead);

    auto placeAt = [&](float share, float above)
    {
        return bridge.at(from.offset + across * share,
                         plazaGround + above,
                         from.station + ahead * share);
    };

    auto addPlazaBar = [&](const Vec3& start, const Vec3& end, float thickness)
    {
        bridge.addBar({.from = start,
                       .to = end,
                       .thickness = thickness,
                       .farThickness = onlyNearPlazaBars,
                       .colour = plazaIron});
    };

    auto kerb = Landmarks::Deck {.path = {}, .depth = kerbDepth};

    for (auto share: {0.f, 1.f})
        kerb.path.add(
            {placeAt(share, kerbTop), -kerbHalfWidth, kerbHalfWidth, heading});

    bridge.add((from.station + to.station) * 0.5f, {std::move(kerb), plazaKerb});

    addPlazaBar(placeAt(0.f, height), placeAt(1.f, height), 0.06f);
    addPlazaBar(placeAt(0.f, lowerRail), placeAt(1.f, lowerRail), 0.04f);

    auto numPanels = (int) std::ceil(length / longestPanel);
    auto numPickets = (int) std::ceil(length / picketSpacing);

    for (auto post = 0; post <= numPanels; ++post)
    {
        auto share = (float) post / (float) numPanels;
        addPlazaBar(placeAt(share, 0.1f), placeAt(share, height + 0.16f), 0.08f);
    }

    for (auto picket = 1; picket < numPickets; ++picket)
    {
        auto share = (float) picket / (float) numPickets;
        addPlazaBar(placeAt(share, lowerRail), placeAt(share, height), 0.022f);
    }

    bridge.footprints.add({(from.station + to.station) * 0.5f,
                           (from.offset + to.offset) * 0.5f,
                           length,
                           2.f * kerbHalfWidth,
                           plazaGround + height,
                           heading});
}

// Clipped flat, with its middle line on the ground.
void addPlazaHedge(Bridge& bridge, std::span<const BridgePoint> line)
{
    constexpr auto up = Vec3 {0.f, 1.f, 0.f};
    auto hedge = Landmarks::Sweep {.section = {{-0.1f, -0.3f},
                                               {-0.1f, 0.3f},
                                               {0.42f, 0.36f},
                                               {0.58f, 0.24f},
                                               {0.58f, -0.24f},
                                               {0.42f, -0.36f}}};
    auto middle = 0.f;

    for (auto index = std::size_t {}; index < line.size(); ++index)
    {
        auto& before = line[index > 0 ? index - 1 : 0];
        auto& after = line[std::min(index + 1, line.size() - 1)];
        auto& [offset, station] = line[index];
        auto heading =
            std::atan2(after.offset - before.offset, after.station - before.station);

        middle += station / (float) line.size();
        hedge.path.add({bridge.at(offset, plazaGround, station),
                        up,
                        {std::cos(heading), 0.f, std::sin(heading)}});
    }

    bridge.add(middle, {std::move(hedge), plazaHedge});
}

struct PlantedRow
{
    float station = 0.f;
    float left = 0.f;
    float right = 0.f;
};

// A lawn between fences, with hedges inside them where it is wide enough.
void addPlazaLawn(Bridge& bridge, std::span<const PlantedRow> rows)
{
    constexpr auto fenceHeight = 1.026f;
    constexpr auto hedgeInset = 0.75f;
    constexpr auto narrowestHedged = 3.2f;

    auto addFenceBetween = [&](BridgePoint from, BridgePoint to)
    { addPlazaFence(bridge, {from, to, fenceHeight}); };

    auto leftHedge = eacp::Vector<BridgePoint> {};
    auto rightHedge = eacp::Vector<BridgePoint> {};

    for (auto index = std::size_t {}; index < rows.size(); ++index)
    {
        auto [station, left, right] = rows[index];

        if (right - left > narrowestHedged)
        {
            leftHedge.add({left + hedgeInset, station});
            rightHedge.add({right - hedgeInset, station});
        }

        if (index == 0)
            continue;

        auto& before = rows[index - 1];
        addFenceBetween({before.left, before.station}, {left, station});
        addFenceBetween({before.right, before.station}, {right, station});
    }

    for (auto& end: {rows.front(), rows.back()})
        addFenceBetween({end.left, end.station}, {end.right, end.station});

    for (auto& hedge: {leftHedge, rightHedge})
        if (hedge.size() > 1)
            addPlazaHedge(bridge, {hedge.data(), (std::size_t) hedge.size()});
}

// A round bench about a tree.
void addPlazaBench(Bridge& bridge, BridgePoint tree)
{
    constexpr auto radius = 1.413f;
    constexpr auto seatDepth = 0.411f;
    constexpr auto seatTop = 0.469f;
    constexpr auto seatBottom = 0.4f;
    constexpr auto numSides = 24;
    constexpr auto sidesPerLeg = 3;
    constexpr auto up = Vec3 {0.f, 1.f, 0.f};

    auto centre = bridge.at(tree.offset, plazaGround, tree.station);
    auto seat = Landmarks::Sweep {.section = {{seatBottom, -seatDepth},
                                              {seatBottom, 0.f},
                                              {seatTop, 0.f},
                                              {seatTop, -seatDepth}},
                                  .path = {},
                                  .isRing = true};

    for (auto side = 0; side < numSides; ++side)
    {
        auto turn = eacp::Maths::radians(360.f * (float) side / (float) numSides);
        auto outwards = Vec3 {std::sin(turn), 0.f, std::cos(turn)};
        seat.path.add({centre + outwards * radius, up, outwards});

        if (side % sidesPerLeg != 0)
            continue;

        auto foot = centre + outwards * (radius - seatDepth * 0.5f);
        bridge.addBar({.from = foot - up * 0.05f,
                       .to = foot + up * 0.43f,
                       .thickness = 0.1f,
                       .farThickness = onlyNearPlazaBars,
                       .colour = plazaIron,
                       .facing = {1.f, 0.f, 0.f}});
    }

    bridge.add(tree.station, {std::move(seat), plazaWood});
    bridge.footprints.add({tree.station,
                           tree.offset,
                           2.f * radius,
                           2.f * radius,
                           plazaGround + seatTop});
}

constexpr auto promenadeLawn = std::to_array<PlantedRow>({
    {10.412f, -6.138f, -4.623f},
    {11.126f, -8.064f, -3.214f},
    {12.14f, -9.325f, -2.956f},
    {14.428f, -10.57f, -2.912f},
    {16.685f, -11.001f, -3.657f},
    {18.953f, -10.87f, -3.675f},
    {21.627f, -9.95f, -3.679f},
    {24.083f, -8.634f, -3.683f},
    {27.811f, -6.262f, -3.713f},
    {29.742f, -5.042f, -3.784f},
});

constexpr auto parkRowLawn = std::to_array<PlantedRow>({
    {-3.632f, 37.509f, 41.717f},
    {-2.126f, 31.002f, 40.472f},
    {.15f, 21.834f, 38.882f},
    {2.39f, 13.384f, 37.228f},
    {4.97f, 12.175f, 35.791f},
    {8.82f, 11.58f, 33.116f},
    {16.96f, 11.484f, 29.414f},
    {23.572f, 11.213f, 27.218f},
    {31.804f, 11.035f, 25.003f},
    {42.4f, 10.861f, 23.316f},
    {53.165f, 10.561f, 21.289f},
    {60.018f, 10.487f, 19.918f},
    {66.931f, 10.669f, 17.208f},
    {72.541f, 10.992f, 14.456f},
    {76.273f, 11.22f, 12.093f},
});

constexpr auto cornerLawn = std::to_array<PlantedRow>({
    {9.62f, -21.012f, -13.721f},
    {11.044f, -19.828f, -14.531f},
    {12.392f, -18.872f, -15.232f},
    {13.714f, -17.495f, -15.982f},
});

// Towards the loop and the exit, with a gap for the way to the subway.
constexpr auto plazaEdgeAtTheLoop = std::to_array<BridgePoint>({
    {-26.69f, 47.44f},
    {-25.09f, 48.05f},
    {-21.97f, 49.46f},
    {-18.95f, 51.11f},
    {-17.51f, 52.02f},
    {-16.54f, 52.51f},
    {-16.54f, 39.4f},
    {-18.62f, 34.93f},
});

constexpr auto plazaEdgeAtTheExit = std::to_array<BridgePoint>({
    {-24.21f, 26.87f},
    {-27.66f, 23.38f},
    {-30.18f, 21.29f},
    {-34.24f, 18.52f},
    {-38.58f, 16.26f},
    {-40.09f, 15.61f},
});
} // namespace

void addBrooklynPlaza(Bridge& bridge)
{
    constexpr auto fenceHeight = 0.809f;

    auto addPlazaEdge = [&](std::span<const BridgePoint> line)
    {
        for (auto index = std::size_t {1}; index < line.size(); ++index)
            addPlazaFence(bridge, {line[index - 1], line[index], fenceHeight});
    };

    addPlazaEdge(plazaEdgeAtTheLoop);
    addPlazaEdge(plazaEdgeAtTheExit);

    addPlazaLawn(bridge, promenadeLawn);
    addPlazaLawn(bridge, parkRowLawn);
    addPlazaLawn(bridge, cornerLawn);

    addPlazaBench(bridge, {-30.32f, 31.27f});
    addPlazaBench(bridge, {-36.42f, 29.85f});
}
} // namespace blendiny::Bridges
