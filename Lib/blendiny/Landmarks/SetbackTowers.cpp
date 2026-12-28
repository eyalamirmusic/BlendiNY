#include "LandmarkEntries.h"
#include "TierStack.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

// More of the towers that the city's data describes as a single box. Their sizes,
// and the colours that are written out here, are from districts/billionaires.js,
// hudson.js, skylineTerraces.js, skylineTowers.js and wallSouth.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
namespace blendiny::Landmarks::SetbackTowers
{
namespace
{
using namespace Towers;

using Shapes::SrgbColour;
using World::PointXZ;
using World::Ring;

constexpr auto silver = SrgbColour {0xa7, 0xb4, 0xba};

Ring scaled(const Ring& ring, float ratio)
{
    auto result = Ring {};

    for (auto [x, z]: ring)
        result.add({x * ratio, z * ratio});

    return result;
}

// The Spiral's terrace climbs once round all four sides, twice. Each of its steps
// is a slice of the tower, and the next side starts behind the finished terrace.
struct SpiralTerrace
{
    static constexpr auto bottom = 23.22f;
    static constexpr auto top = 302.19f;
    static constexpr auto stepsPerSide = std::array {10, 6, 10, 6, 8, 6, 8, 6};
    static constexpr auto rise = (top - bottom) / 60.f;

    // Turned a quarter for every side, so that the terrace is always at +z.
    struct Plan
    {
        PointXZ toTower(PointXZ point) const
        {
            switch (side)
            {
                case 0:
                    return point;
                case 1:
                    return {point.z, -point.x};
                case 2:
                    return {-point.x, -point.z};
                default:
                    return {-point.z, point.x};
            }
        }

        Ring toTower(const Ring& ring) const
        {
            auto turned = Ring {};

            for (auto point: ring)
                turned.add(toTower(point));

            return turned;
        }

        int side = 0;
        float west = 0.f;
        float north = 0.f;
        float east = 0.f;
        float south = 0.f;
    };

    Plan planOf(int side) const
    {
        switch (side)
        {
            case 0:
                return {side, west, north, east, south};
            case 1:
                return {side, -south, west, -north, east};
            case 2:
                return {side, -east, -south, -west, -north};
            default:
                return {side, north, -east, south, -west};
        }
    }

    void finish(int side, float setback)
    {
        switch (side)
        {
            case 0:
                south -= setback;
                break;
            case 1:
                east -= setback;
                break;
            case 2:
                north += setback;
                break;
            default:
                west += setback;
                break;
        }
    }

    void addTo(Stack& stack, eacp::Vector<Solid>& hedges)
    {
        auto step = 0;

        for (auto index = std::size_t {0}; index < stepsPerSide.size(); ++index)
        {
            auto side = (int) index % 4;
            auto setback = side % 2 == 0 ? 3.54f : 6.04f;
            addSide(stack, hedges, planOf(side), stepsPerSide[index], setback, step);
            finish(side, setback);
        }
    }

    static void addSide(Stack& stack,
                        eacp::Vector<Solid>& hedges,
                        const Plan& plan,
                        int numSteps,
                        float setback,
                        int& step)
    {
        constexpr auto planting = SrgbColour {0x53, 0x6b, 0x41};
        constexpr auto hedgeHeight = 1.38f;
        constexpr auto hedgeDepth = 1.18f;
        constexpr auto fromEdge = 0.63f;

        auto [side, west, north, east, south] = plan;
        auto back = south - setback;
        auto width = (east - west) / (float) numSteps;

        for (auto index = 0; index < numSteps; ++index, ++step)
        {
            auto from = west + width * (float) index;
            auto to = from + width;
            auto isLast = index + 1 == numSteps;
            auto ring = isLast ? block(west, north, east, back)
                               : Ring {{west, back},
                                       {to, back},
                                       {to, south},
                                       {east, south},
                                       {east, north},
                                       {west, north}};

            auto floor = bottom + rise * (float) step;
            stack.add(plan.toTower(ring), floor, floor + rise);

            auto hedge = block(from + 0.02f,
                               south - fromEdge - hedgeDepth * 0.5f,
                               to - 0.02f,
                               south - fromEdge + hedgeDepth * 0.5f);
            auto planted = plan.toTower(hedge);
            hedges.add({.shape = Frustum {.bottom = floor,
                                          .top = floor + hedgeHeight,
                                          .lower = planted,
                                          .upper = planted},
                        .colour = planting});
        }
    }

    float west = -46.12f;
    float east = 46.12f;
    float north = -25.2f;
    float south = 25.94f;
};

Landmark theSpiral()
{
    constexpr auto lobbyTop = 13.85f;
    constexpr auto top = 314.3f;

    auto lobby = centredBlock({0.2f, 0.55f}, 87.8f, 47.92f);
    auto overhang = centredBlock({0.03f, 0.38f}, 92.51f, 51.4f);

    auto stack =
        Stack {.look = glassWalls(3), .storeys = {SpiralTerrace::rise, lobbyTop}};
    stack.add(lobby, 0.f, lobbyTop);
    stack.add(overhang, lobbyTop, SpiralTerrace::bottom);

    auto solids = eacp::Vector<Solid> {soffit(overhang, lobbyTop, silver)};
    auto terrace = SpiralTerrace {};
    terrace.addTo(stack, solids);

    constexpr auto behindTerrace = 0.155f;
    stack.look = glassWalls(4);
    stack.add(block(terrace.west + behindTerrace,
                    terrace.north + behindTerrace,
                    terrace.east - behindTerrace,
                    terrace.south - behindTerrace),
              SpiralTerrace::top,
              top);

    return {.name = "The Spiral",
            .bins = {1090122},
            .frame = {{-1820.541f, -3132.976f}, 0.059252f},
            .tiers = std::move(stack.tiers),
            .solids = std::move(solids),
            .streetWalls = {lobby}};
}

Landmark fourWorldTrade()
{
    constexpr auto podiumTop = 55.79f;
    constexpr auto terrace = 218.45f;
    constexpr auto top = 297.72f;

    constexpr auto northEast = PointXZ {37.53f, -31.725f};
    constexpr auto southEast = PointXZ {43.67f, 27.895f};
    constexpr auto southWest = PointXZ {-26.45f, 31.665f};

    // Moved in from Blendi's, which hangs over a notch in the surveyed plot.
    constexpr auto northWest = PointXZ {-30.72f, -27.885f};

    auto stack = Stack {.look = glassWalls(3, 31), .storeys = {4.096f, 6.91f}};

    // As surveyed.
    stack.add({{43.83f, 27.975f},
               {37.54f, -31.955f},
               {-30.76f, -28.265f},
               {-30.51f, -23.625f},
               {-43.83f, -22.985f},
               {-27.14f, 31.955f}},
              0.f,
              podiumTop);
    stack.add({northEast, northWest, southWest, southEast}, podiumTop, terrace);
    stack.add({northEast, northWest, southWest, {18.51f, 29.287f}}, terrace, top);

    return {.name = "4 World Trade Center",
            .bins = {1088795},
            .frame = {{-23.23f, 1638.185f}, 0.f},
            .tiers = std::move(stack.tiers)};
}

Landmark centralParkSouth220()
{
    struct Step
    {
        float top;
        float west;
        float north;
        float east;
        float south;
    };

    constexpr auto limestone = SrgbColour {0xd7, 0xcb, 0xb6};
    constexpr auto courtWall = SrgbColour {0xbe, 0xb7, 0xa7};
    constexpr auto villaTop = 57.91f;
    constexpr auto steps =
        std::array {Step {29.86f, -30.14f, 0.076f, 9.42f, 30.03f},
                    Step {61.f, -30.14f, 4.1f, 9.42f, 28.91f},
                    Step {107.f, -30.14f, 7.03f, 9.42f, 26.98f},
                    Step {226.61f, -30.14f, 8.15f, 9.42f, 25.08f},
                    Step {263.2f, -28.1f, 8.15f, 7.48f, 25.08f},
                    Step {275.f, -24.76f, 8.15f, 4.58f, 25.08f},
                    Step {286.14f, -22.17f, 8.15f, 1.77f, 25.08f}};

    auto stack = Stack {.look = {.type = olderOfficeWalls, .tint = 19},
                        .storeys = {4.12f, 7.26f}};
    auto add = [&](Ring ring, float bottom, float top) -> Tier&
    {
        auto& tier = stack.add(std::move(ring), bottom, top);
        tier.wallColour = limestone;
        return tier;
    };

    add(block(7.87f, -30.08f, 29.89f, -6.48f), 0.f, villaTop);
    add(block(9.09f, -28.09f, 28.52f, -7.11f), villaTop, 68.92f);

    auto bottom = 0.f;

    for (auto [top, west, north, east, south]: steps)
    {
        add(block(west, north, east, south), bottom, top);
        bottom = top;
    }

    makeBlank(add(centredBlock({-10.18f, 18.53f}, 16.56f, 12.809f), bottom, 290.26f),
              courtWall);
    makeBlank(add(block(27.07f, -6.45f, 29.95f, 29.95f), 0.f, 7.04f), courtWall);

    return {.name = "220 Central Park South",
            .bins = {1090184},
            .frame = {{-1178.167f, -5099.976f}, gridTurn},
            .tiers = std::move(stack.tiers)};
}

// The stepped lid on a roof, and the four piers that rise past its corners.
eacp::Vector<Solid>
    roofCap(float width, float depth, float roof, SrgbColour lid, SrgbColour piers)
{
    constexpr auto steel = SrgbColour {0x82, 0x86, 0x83};
    constexpr auto lidTop = 1.4f;
    constexpr auto stepHeight = 0.461f;

    auto solids = eacp::Vector<Solid> {
        blockBetween({}, width, depth, roof, roof + lidTop, lid)};

    for (auto step = 0; step < 3; ++step)
    {
        auto bottom = roof + lidTop + stepHeight * (float) step;
        solids.add(blockBetween({},
                                width * (0.873f - 0.063f * (float) step),
                                depth * (0.843f - 0.092f * (float) step),
                                bottom,
                                bottom + stepHeight,
                                steel));
    }

    for (auto x: {-1.f, 1.f})
        for (auto z: {-1.f, 1.f})
            solids.add(blockBetween({x * width * 0.432f, z * depth * 0.453f},
                                    0.959f,
                                    0.924f,
                                    roof,
                                    roof + 4.05f,
                                    piers));

    return solids;
}

Landmark parkPlace30()
{
    struct Step
    {
        float top;
        float width;
        float depth;
    };

    constexpr auto podiumTop = 73.2f;
    constexpr auto stone = SrgbColour {0xcc, 0xbf, 0xb1};
    constexpr auto cream = SrgbColour {0xe5, 0xd9, 0xc7};
    constexpr auto steps = std::array {Step {187.64f, 32.15f, 39.75f},
                                       Step {247.92f, 29.37f, 35.41f},
                                       Step {264.6f, 24.95f, 31.82f},
                                       Step {277.8f, 22.36f, 26.5f}};

    auto stack = Stack {.look = {.type = olderOfficeWalls, .tint = 18},
                        .storeys = {3.352f, 6.3f}};

    // As surveyed.
    stack.add({{-15.63f, -21.539f},
               {-18.659f, -18.21f},
               {-18.634f, 19.222f},
               {-15.611f, 22.629f},
               {18.259f, 22.597f},
               {18.229f, -21.571f}},
              0.f,
              podiumTop);

    auto bottom = podiumTop;

    for (auto [top, width, depth]: steps)
    {
        stack.add(centredBlock({}, width, depth), bottom, top);
        bottom = top;
    }

    return {.name = "30 Park Place",
            .bins = {1089428},
            .frame = {{31.f, 1272.f}, 0.041f},
            .tiers = std::move(stack.tiers),
            .solids = roofCap(22.36f, 26.5f, bottom, cream, stone)};
}

Landmark greenwichStreet125()
{
    constexpr auto podiumTop = 25.842f;
    constexpr auto terrace = 254.91f;
    constexpr auto top = 278.14f;

    // As surveyed.
    auto plot = Ring {{16.797f, 11.363f},
                      {16.383f, -12.396f},
                      {-19.703f, -12.737f},
                      {-15.831f, 10.87f}};

    auto stack = Stack {.look = glassWalls(2, 31), .storeys = {3.1345f, 5.441f}};
    stack.add(plot, 0.f, podiumTop);
    stack.add(scaled(plot, 0.954f), podiumTop, terrace);
    stack.add(scaled(plot, 0.951f), terrace, top);

    return {.name = "125 Greenwich Street",
            .bins = {1090832},
            .frame = {{-3.f, 1787.f}, 0.066f},
            .tiers = std::move(stack.tiers),
            .solidsAxis = {-0.9f, -0.687f},
            .solids = roofCap(
                28.344f, 21.02f, top, {0x82, 0x86, 0x83}, {0xc2, 0xc7, 0xc8})};
}

// 15 Hudson Yards starts as a rectangle and turns into four round lobes.
Ring lobesAt(float climbed)
{
    constexpr auto numCorners = 24;
    constexpr auto squareness = 0.217f;

    auto share = std::pow(climbed, 1.59f);
    auto squared = [](float value)
    { return std::copysign(std::pow(std::abs(value), squareness), value); };

    auto ring = Ring {};

    for (auto corner = 0; corner < numCorners; ++corner)
    {
        auto turn =
            (float) corner * 2.f * std::numbers::pi_v<float> / (float) numCorners;
        auto isOnAxis = corner % (numCorners / 2) == 0;
        auto sine = isOnAxis ? 0.f : std::sin(turn);
        auto cosine =
            corner % (numCorners / 2) == numCorners / 4 ? 0.f : std::cos(turn);
        auto reach = 1.f - 0.143f * std::cos(4.f * turn);

        // Halfway up, Blendi's lobes bulge out over the edge of the surveyed plot.
        constexpr auto halfPlot = 14.5f;
        auto across =
            std::lerp(squared(sine) * 14.37f, sine * 16.12f * reach, share);

        ring.add(
            {std::clamp(across, -halfPlot, halfPlot),
             std::lerp(squared(cosine) * 23.16f, cosine * 18.33f * reach, share)});
    }

    return ring;
}

Landmark hudsonYards15()
{
    constexpr auto numSteps = 8;
    constexpr auto lobbyTop = 7.6f;
    constexpr auto top = 276.f;
    constexpr auto stepHeight = top / (float) numSteps;

    // The Shed beside it, in the same building record: a hall under a shell that
    // hangs over it on every side.
    constexpr auto shellBottom = 10.14f;
    constexpr auto shellTop = 36.889f;
    constexpr auto shellColour = SrgbColour {0xaf, 0xb7, 0xba};
    auto hall = block(15.3f, -19.48f, 55.07f, 19.4f);
    auto shell = centredBlock({36.55f, -0.06f}, 41.56f, 42.428f);

    auto stack = Stack {.look = glassWalls(4), .storeys = {3.43f, lobbyTop}};
    stack.add(hall, 0.f, shellBottom);
    makeBlank(stack.add(shell, shellBottom, shellTop), shellColour);
    stack.add(lobesAt(0.f), 0.f, lobbyTop);

    for (auto step = 0; step < numSteps; ++step)
        stack.addLeaning(lobesAt((float) step / (float) numSteps),
                         lobesAt((float) (step + 1) / (float) numSteps),
                         step == 0 ? lobbyTop : stepHeight * (float) step,
                         stepHeight * (float) (step + 1));

    constexpr auto yards = Frame {{-1921.668f, -2878.565f}, gridTurn};

    return {.name = "15 Hudson Yards",
            .bins = {1089411},
            .frame = {yards.toWorld({-62.78f, 70.23f}), gridTurn},
            .tiers = std::move(stack.tiers),
            .solids = {soffit(shell, shellBottom, shellColour)},
            .streetWalls = {lobesAt(0.f), hall}};
}

// Slopes from a ridge along one side down to the opposite one. Positions are
// measured from the solids' axis.
Solid slopingRoof(
    const Ring& foot, const Ring& ridge, float bottom, float top, SrgbColour colour)
{
    return {
        .shape =
            Frustum {.bottom = bottom, .top = top, .lower = foot, .upper = ridge},
        .colour = colour};
}

// The Citigroup Center: a square tower on a core and four legs, which stand below
// the middle of its sides. It reaches 14 m beyond the surveyed outline.
Landmark lexingtonAvenue601()
{
    constexpr auto white = SrgbColour {0xd5, 0xd9, 0xdb};
    constexpr auto concrete = SrgbColour {0xaa, 0xa5, 0x9c};
    constexpr auto aluminium = SrgbColour {0xbb, 0xc1, 0xc3};

    constexpr auto axis = PointXZ {-34.4f, -0.41f};
    constexpr auto slabBottom = 34.75f;
    constexpr auto shaftBottom = 36.43f;
    constexpr auto shaftTop = 230.95f;
    constexpr auto top = 279.f;
    constexpr auto shaftWidth = 48.f;
    constexpr auto slabWidth = 48.1f;
    constexpr auto toLeg = 21.f;
    constexpr auto ridgeWidth = 0.05f;

    constexpr auto churchTop = 9.46f;
    constexpr auto churchRidge = 25.22f;
    constexpr auto churchCentre = PointXZ {-51.93f, -21.28f};

    auto core = centredBlock(axis, 15.4f, 15.3f);
    auto northLeg = centredBlock({axis.x, axis.z - toLeg}, 6.94f, 6.04f);
    auto southLeg = centredBlock({axis.x, axis.z + toLeg}, 6.94f, 6.04f);
    auto westLeg = centredBlock({axis.x - toLeg, axis.z}, 6.04f, 6.94f);
    auto eastLeg = centredBlock({axis.x + toLeg, axis.z}, 6.04f, 6.94f);
    auto church = centredBlock(churchCentre, 18.27f, 15.79f);
    auto atrium = centredBlock({13.56f, -0.5f}, 38.4f, 58.f);
    auto eastWing = centredBlock({47.28f, -14.31f}, 28.58f, 29.51f);

    // This seed joins the windows into bands.
    auto stack = Stack {.look = {.seed = 3, .type = midCenturyWalls, .tint = 18},
                        .storeys = {3.473f, 6.5f}};

    stack.add(core, 0.f, slabBottom);

    for (auto& leg: {northLeg, southLeg, westLeg, eastLeg})
        makeBlank(stack.add(leg, 0.f, slabBottom), white);

    auto slab = centredBlock(axis, slabWidth, slabWidth);
    makeBlank(stack.add(slab, slabBottom, shaftBottom), white);
    stack.add(centredBlock(axis, shaftWidth, shaftWidth), shaftBottom, shaftTop);
    stack.add(atrium, 0.f, 25.68f);
    stack.add(eastWing, 0.f, 25.59f);

    for (auto& tier: stack.tiers)
        tier.wallColour = white;

    makeBlank(stack.add(church, 0.f, churchTop), concrete);

    auto half = shaftWidth * 0.5f;
    auto roof = slopingRoof(centredBlock({}, shaftWidth, shaftWidth),
                            block(-half, -half, half, -half + ridgeWidth),
                            shaftTop,
                            top,
                            aluminium);

    constexpr auto churchFromAxis =
        PointXZ {churchCentre.x - axis.x, churchCentre.z - axis.z};
    auto churchFoot = centredBlock(churchFromAxis, 18.33f, 15.81f);
    auto churchSouth = churchFromAxis.z + 15.81f * 0.5f;
    auto churchRoof = slopingRoof(churchFoot,
                                  block(churchFromAxis.x - 18.33f * 0.5f,
                                        churchSouth - ridgeWidth,
                                        churchFromAxis.x + 18.33f * 0.5f,
                                        churchSouth),
                                  churchTop,
                                  churchRidge,
                                  aluminium);

    return {
        .name = "601 Lexington Avenue",
        .bins = {1036474},
        .frame = {{96.942f, -4770.302f}, 0.069728f},
        .tiers = std::move(stack.tiers),
        .solidsAxis = axis,
        .solids = {soffit(centredBlock({}, slabWidth, slabWidth), slabBottom, white),
                   std::move(roof),
                   std::move(churchRoof)},
        .streetWalls = {
            core, northLeg, southLeg, westLeg, eastLeg, church, atrium, eastWing}};
}
} // namespace
} // namespace blendiny::Landmarks::SetbackTowers

namespace blendiny::Landmarks
{
eacp::Vector<Landmark> setbackTowers()
{
    using namespace SetbackTowers;

    return {theSpiral(),
            fourWorldTrade(),
            centralParkSouth220(),
            parkPlace30(),
            greenwichStreet125(),
            hudsonYards15(),
            lexingtonAvenue601()};
}
} // namespace blendiny::Landmarks
