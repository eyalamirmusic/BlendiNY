#include "FlatironOrnament.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace FlatironOrnament
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;
using Stop = RoundedPlan::Stop;
using Section = eacp::Vector<Sweep::Step>;

// The sections, sizes and colours are from districts/flatiron.js in Blendi's
// Manhattan, MIT License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto stone = SrgbColour {0xd1, 0xc2, 0xac};
constexpr auto cream = SrgbColour {0xe9, 0xda, 0xc1};
constexpr auto sunlit = SrgbColour {0xf9, 0xec, 0xd6};
constexpr auto underside = SrgbColour {0x67, 0x59, 0x4e};
constexpr auto copper = SrgbColour {0x5e, 0x7d, 0x70};
constexpr auto darkCopper = SrgbColour {0x49, 0x56, 0x47};
constexpr auto parapetStone = SrgbColour {0x9a, 0x90, 0x82};
constexpr auto ivory = SrgbColour {0xd7, 0xce, 0xba};
constexpr auto carvedStone = SrgbColour {0x9d, 0x90, 0x81};

// Behind the flat walls that stand for the round corners.
constexpr auto insideWall = -0.25f;

// Edges per round corner, each a turn of about 10 degrees.
constexpr auto southEastEdges = 11;
constexpr auto prowEdges = 16;
constexpr auto southWestEdges = 9;

Sweep::Station stationAt(const Stop& stop)
{
    return {{stop.at.x, 0.f, stop.at.z},
            {0.f, 1.f, 0.f},
            {std::sin(stop.facing), 0.f, std::cos(stop.facing)}};
}

eacp::Vector<Sweep::Station> pathRound(const RoundedPlan& plan)
{
    auto path = eacp::Vector<Sweep::Station> {};

    for (auto& stop:
         plan.stops({{1, southEastEdges}, {1, prowEdges}, {1, southWestEdges}}))
        path.add(stationAt(stop));

    return path;
}

eacp::Vector<Sweep::Station> pathFromProwToProw(const RoundedPlan& plan)
{
    constexpr auto prowStart = 1 + southEastEdges + 1;
    constexpr auto prowEnd = prowStart + prowEdges;

    auto ring = pathRound(plan);
    auto path = eacp::Vector<Sweep::Station> {};

    for (auto index = prowEnd; index <= ring.size() + prowStart; ++index)
        path.add(ring[index % ring.size()]);

    return path;
}

Section ledgeSection(float height, float depth, bool hasTeeth)
{
    auto frieze = depth * 0.8f;
    auto section = Section {{height - frieze - 0.27f, insideWall},
                            {height - frieze - 0.22f, 0.193f, cream}};

    if (hasTeeth)
    {
        section.add({height - 0.391f, 0.193f, cream});
        section.add({height - 0.35f, depth - 0.096f, underside});
        section.add({height - 0.194f, depth - 0.096f, cream});
    }
    else
    {
        section.add({height - 0.23f, 0.193f, cream});
        section.add({height - 0.19f, 0.24f, sunlit});
    }

    section.add({height - 0.18f, depth, underside});
    section.add({height - 0.05f, depth, stone});
    section.add({height - 0.047f, depth + 0.055f, cream});
    section.add({height + 0.025f, depth + 0.055f, sunlit});
    section.add({height + 0.06f, insideWall, cream});

    return section;
}

Section mainCorniceSection()
{
    return {{80.77f, insideWall},
            {80.84f, 0.19f, stone},
            {81.023f, 0.19f, cream},
            {81.08f, 0.52f, cream},
            {81.43f, 0.52f, stone},
            {81.56f, 1.49f, underside},
            {81.64f, 1.49f, cream},
            {81.68f, 1.58f, sunlit},
            {81.89f, 1.58f, cream},
            {81.96f, 1.7f, stone},
            {82.09f, 1.7f, sunlit},
            {82.15f, 1.25f, cream},
            {82.43f, 1.25f, cream},
            {82.51f, 1.4f, stone},
            {82.577f, 1.405f, sunlit},
            {82.589f, 1.455f, darkCopper},
            {82.646f, 1.455f, copper},
            {82.65f, insideWall, cream}};
}

Section parapetSection()
{
    constexpr auto back = -0.035f;

    return {{82.6f, back},
            {82.6f, 0.25f, parapetStone},
            {83.28f, 0.25f, parapetStone},
            {83.31f, 0.63f, cream},
            {83.51f, 0.63f, sunlit},
            {83.52f, back, cream}};
}

Section shopCorniceSection()
{
    return {{5.21f, insideWall},
            {5.3f, 0.35f, stone},
            {5.47f, 0.35f, cream},
            {5.53f, 0.46f, cream},
            {5.61f, 0.46f, sunlit},
            {5.68f, insideWall, stone}};
}

void addCornices(eacp::Vector<Solid>& solids, const RoundedPlan& plan)
{
    struct Ledge
    {
        float height;
        float depth;
        bool hasTeeth = false;
    };

    auto path = pathRound(plan);

    for (auto [height, depth, hasTeeth]: {Ledge {10.38f, 0.71f, true},
                                          Ledge {14.94f, 0.38f, true},
                                          Ledge {19.33f, 0.58f},
                                          Ledge {26.87f, 0.31f},
                                          Ledge {64.87f, 0.46f, true},
                                          Ledge {69.26f, 0.74f},
                                          Ledge {78.22f, 0.46f}})
        solids.add(
            {Sweep {ledgeSection(height, depth, hasTeeth), path, true}, stone});

    solids.add({Sweep {mainCorniceSection(), path, true}, stone});
    solids.add({Sweep {parapetSection(), path, true}, stone});
    solids.add({Sweep {shopCorniceSection(), pathFromProwToProw(plan)}, stone});
}

// A plate parallel to the wall at a stop. It is across and outwards from there.
Solid plateAt(const Stop& stop, Slab plate, SrgbColour colour)
{
    auto sine = std::sin(stop.facing);
    auto cosine = std::cos(stop.facing);
    auto across = stop.at.x * cosine - stop.at.z * sine;
    auto outwards = stop.at.x * sine + stop.at.z * cosine;

    for (auto& corner: plate.outline)
        corner.across += across;

    plate.back += outwards;
    plate.front += outwards;

    return {std::move(plate), colour, 1, stop.facing};
}

Slab uprightBox(float width, float bottom, float top, float back, float front)
{
    auto side = width * 0.5f;
    return {
        {{-side, bottom}, {side, bottom}, {side, top}, {-side, top}}, back, front};
}

void addBracketsAndPosts(eacp::Vector<Solid>& solids, const RoundedPlan& plan)
{
    for (auto& stop: plan.stopsEvery(0.88f))
        solids.add(
            plateAt(stop, uprightBox(0.32f, 81.095f, 81.55f, 0.36f, 1.31f), cream));

    auto post = 0;

    for (auto& stop: plan.stopsEvery(1.96f))
    {
        auto width = post++ % 5 == 0 ? 0.41f : 0.17f;
        solids.add(
            plateAt(stop, uprightBox(width, 82.6f, 83.355f, 0.2f, 0.6f), stone));
    }
}

// Its flat outer part hides the square corners of the window behind.
Solid archAt(const Stop& middle, const ArchedOpenings& openings)
{
    constexpr auto numEdges = 10;
    constexpr auto mouldingWidth = 0.32f;
    constexpr auto mouldingDepth = 0.18f;
    constexpr auto spandrelWidth = 0.81f;
    constexpr auto spandrelDepth = 0.03f;

    auto radius = openings.width * 0.5f;
    auto arch = Sweep {};
    arch.section = {{radius, insideWall},
                    {radius, mouldingDepth, underside},
                    {radius + mouldingWidth, mouldingDepth, cream},
                    {radius + mouldingWidth, spandrelDepth, stone},
                    {radius + spandrelWidth, spandrelDepth, stone},
                    {radius + spandrelWidth, insideWall, stone}};

    auto wall = stationAt(middle);
    auto across = cross(wall.upwards, wall.outwards);
    auto centre = wall.at + wall.upwards * openings.springing;

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        auto turn = std::numbers::pi_v<float> * (float) edge / (float) numEdges;
        auto fromCentre = across * -std::cos(turn) + wall.upwards * std::sin(turn);
        arch.path.add({centre, fromCentre, wall.outwards});
    }

    return {std::move(arch), stone};
}

void addArcade(eacp::Vector<Solid>& solids,
               const RoundedPlan& plan,
               const ArchedOpenings& openings)
{
    for (auto index = 0; index < plan.getSides().size(); ++index)
    {
        auto& side = plan.getSides()[index];
        auto numBays = openings.baysPerSide[index];

        auto stopAt = [&](float bays)
        {
            auto along = side.length * bays / (float) numBays;
            return Stop {side.at(along), side.facing};
        };

        for (auto bay = 0; bay < numBays; ++bay)
            solids.add(archAt(stopAt((float) bay + 0.5f), openings));

        auto pier =
            uprightBox(0.45f, openings.bottom, openings.top, insideWall, 0.18f);

        for (auto bay = 0; bay <= numBays; ++bay)
            solids.add(plateAt(stopAt((float) bay), pier, cream));
    }
}

struct TurnedBox
{
    Slab slab() const
    {
        auto sine = std::sin(turn);
        auto cosine = std::cos(turn);
        auto plate = uprightBox(
            width, -height * 0.5f, height * 0.5f, middle - depth * 0.5f, 0.f);
        plate.front = middle + depth * 0.5f;

        for (auto& corner: plate.outline)
            corner = {across + corner.across * cosine - corner.height * sine,
                      up + corner.across * sine + corner.height * cosine};

        return plate;
    }

    float across;
    float up;
    float middle;

    float width;
    float height;
    float depth;

    // Radians, counter-clockwise seen from outside.
    float turn = 0.f;
};

Slab roundPlate(float height, float radius, float back, float front)
{
    constexpr auto numCorners = 16;

    auto plate = Slab {{}, back, front};

    for (auto corner = 0; corner < numCorners; ++corner)
    {
        auto turn = 2.f * std::numbers::pi_v<float> * (float) corner / numCorners;
        plate.outline.add(
            {radius * std::cos(turn), height + radius * std::sin(turn)});
    }

    return plate;
}

// One of a mirrored pair, on the side of the sign.
Solid scrollAt(const Stop& stop, float sign)
{
    constexpr auto numEdges = 12;
    constexpr auto halfThickness = 0.1f;

    auto wall = stationAt(stop);
    auto across = cross(wall.upwards, wall.outwards);
    auto stations = eacp::Vector<Sweep::Station> {};

    for (auto edge = 0; edge <= numEdges; ++edge)
    {
        constexpr auto turnPerEdge = 0.415f;
        constexpr auto shrinkPerEdge = 0.029f;

        auto radius = 0.577f - shrinkPerEdge * (float) edge;
        auto turn = turnPerEdge * (float) edge - 0.358f;
        auto depth = 0.172f + 0.023f * (float) edge;
        auto sine = std::sin(turn);
        auto cosine = std::cos(turn);
        auto fromCentre = across * (-sign * cosine) + wall.upwards * sine;
        auto aroundCentre = across * (sign * sine) + wall.upwards * cosine;
        auto squareToPath =
            fromCentre * radius + aroundCentre * (shrinkPerEdge / turnPerEdge);

        stations.add({wall.at + across * (sign * 1.279f) + wall.upwards * 85.452f
                          + fromCentre * radius + wall.outwards * depth,
                      eacp::Maths::normalize(squareToPath),
                      wall.outwards});
    }

    if (sign < 0.f)
        std::ranges::reverse(stations);

    return {Sweep {{{-halfThickness, -2.f * halfThickness},
                    {-halfThickness, halfThickness},
                    {halfThickness, halfThickness},
                    {halfThickness, -2.f * halfThickness}},
                   std::move(stations)},
            ivory};
}

void addCrest(eacp::Vector<Solid>& solids, const RoundedPlan& plan)
{
    constexpr auto distanceOut = 0.35f;
    constexpr auto middleOfProw = 4;

    auto stop = plan.stops({{1, 1}, {1, 2}, {1, 1}})[middleOfProw];
    stop.at.x += distanceOut * std::sin(stop.facing);
    stop.at.z += distanceOut * std::cos(stop.facing);

    auto add = [&](const Slab& plate, SrgbColour colour)
    { solids.add(plateAt(stop, plate, colour)); };

    add(uprightBox(4.126f, 82.6f, 83.886f, -0.699f, 0.065f), cream);
    add(TurnedBox {0.f, 83.812f, -0.281f, 3.877f, 0.177f, 0.817f}.slab(), ivory);
    add(TurnedBox {0.f, 84.91f, -0.461f, 1.256f, 1.816f, 0.764f}.slab(), stone);

    for (auto sign: {-1.f, 1.f})
    {
        auto buttress = TurnedBox {
            1.332f * sign, 84.59f, -0.269f, 1.069f, 2.341f, 0.749f, 0.368f * sign};
        add(buttress.slab(), stone);
        solids.add(scrollAt(stop, sign));
    }

    auto shield = Slab {{{-0.898f, 85.655f},
                         {-0.74f, 84.617f},
                         {-0.401f, 84.236f},
                         {0.f, 83.993f},
                         {0.401f, 84.236f},
                         {0.74f, 84.617f},
                         {0.898f, 85.655f},
                         {0.f, 85.955f}},
                        -0.262f,
                        0.415f};
    add(shield, stone);
    add(roundPlate(85.123f, 0.569f, 0.4f, 0.543f), carvedStone);
    add(roundPlate(85.123f, 0.469f, 0.5f, 0.6f), sunlit);

    for (auto place = -2; place <= 2; ++place)
    {
        auto offset = (float) place;
        auto leaf = TurnedBox {offset * 0.168f,
                               85.999f - 0.117f * std::abs(offset),
                               0.412f,
                               0.175f,
                               0.404f,
                               0.191f,
                               offset * -0.194f};
        add(leaf.slab(), ivory);
    }
}
} // namespace FlatironOrnament

eacp::Vector<Solid> flatironOrnament(const RoundedPlan& plan,
                                     const ArchedOpenings& arcade)
{
    auto solids = eacp::Vector<Solid> {};
    FlatironOrnament::addCornices(solids, plan);
    FlatironOrnament::addBracketsAndPosts(solids, plan);
    FlatironOrnament::addArcade(solids, plan, arcade);
    FlatironOrnament::addCrest(solids, plan);

    return solids;
}
} // namespace blendiny::Landmarks
