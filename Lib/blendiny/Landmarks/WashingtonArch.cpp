#include "LandmarkEntries.h"

#include <array>
#include <cmath>
#include <numbers>

namespace blendiny::Landmarks
{
namespace WashingtonArch
{
using eacp::Maths::Vec3;
using Shapes::SrgbColour;

// The sizes and colours are from districts/washington.js in Blendi's Manhattan, MIT
// License, Copyright (c) 2026 Blendi. See THIRD_PARTY.md.
constexpr auto marble = SrgbColour {0xd4, 0xd0, 0xc6};
constexpr auto shadedMarble = SrgbColour {0xc1, 0xb6, 0xa5};
constexpr auto paleMarble = SrgbColour {0xe0, 0xd9, 0xcc};
constexpr auto darkMarble = SrgbColour {0x9b, 0x92, 0x84};
constexpr auto bronzeDoor = SrgbColour {0x56, 0x48, 0x3d};

constexpr auto openingRadius = 4.572f;
constexpr auto springing = 9.9822f;
constexpr auto pierWidth = 4.0894f;
constexpr auto halfDepth = 2.7178f;
constexpr auto depth = 2.f * halfDepth;

constexpr auto halfWidth = openingRadius + pierWidth;
constexpr auto pierMiddle = openingRadius + pierWidth * 0.5f;

constexpr auto cornice = 19.36f;

// So that no gap shows where the ground is lower than at the centre.
constexpr auto foundation = -0.6f;

constexpr auto baseReach = 0.284f;
constexpr auto pedestalWidth = 3.226f;
constexpr auto pedestalFront = halfDepth + 1.2335f;

// From one height to another, round a pier or round the whole arch.
struct Course
{
    float bottom = 0.f;
    float top = 0.f;

    // Metres out of the wall on every side.
    float reach = 0.f;

    SrgbColour colour;
};

struct Monument
{
    void add(const Vec3& middle, const Vec3& size, SrgbColour colour)
    {
        solids.add({box(middle, size), colour});
    }

    void addAround(float across, float width, const Course& course)
    {
        auto& [bottom, top, reach, colour] = course;
        add({across, (bottom + top) * 0.5f, 0.f},
            {width + 2.f * reach, top - bottom, depth + 2.f * reach},
            colour);
    }

    void addBody()
    {
        constexpr auto numEdges = 36;
        auto body = Archway {.left = -halfWidth,
                             .right = halfWidth,
                             .foot = foundation,
                             .top = cornice,
                             .back = -halfDepth,
                             .front = halfDepth};

        for (auto edge = 0; edge <= numEdges; ++edge)
        {
            auto turn = std::numbers::pi_v<float> * (float) edge / (float) numEdges;
            body.curve.add({-openingRadius * std::cos(turn),
                            springing + openingRadius * std::sin(turn)});
        }

        solids.add({std::move(body), marble});
    }

    void addPierCourses(float middle)
    {
        constexpr auto courses =
            std::array {Course {foundation, 0.191f, baseReach, darkMarble},
                        Course {0.191f, 0.445f, 0.2565f, shadedMarble},
                        Course {0.445f, 0.528f, 0.2505f, paleMarble},
                        Course {0.528f, 2.35f, 0.19f, marble},
                        Course {2.35f, 2.467f, 0.2325f, shadedMarble},
                        Course {2.467f, 2.57f, 0.2165f, paleMarble},
                        Course {2.57f, 2.691f, 0.1455f, marble},
                        Course {9.1355f, 9.5f, 0.124f, shadedMarble},
                        Course {9.5f, 9.796f, 0.1815f, shadedMarble},
                        Course {9.796f, 9.983f, 0.3085f, paleMarble}};

        for (auto& course: courses)
            addAround(middle, pierWidth, course);
    }

    // A flat raised field in a narrow frame on every side of the pier.
    void addPierPanels(float middle)
    {
        constexpr auto height = 5.9f;
        constexpr auto fieldHeight = 6.43f;
        constexpr auto bar = 0.085f;

        for (auto side: {-1.f, 1.f})
        {
            auto returnFace = middle + side * pierWidth * 0.5f;
            auto front = side * halfDepth;

            add({returnFace, height, 0.f}, {0.165f, fieldHeight, 4.506f}, marble);
            add({middle, height, front}, {3.401f, fieldHeight, 0.207f}, marble);

            for (auto edge: {-1.f, 1.f})
            {
                add({returnFace, height, edge * 2.248f},
                    {0.267f, fieldHeight + 0.012f, bar},
                    marble);
                add({middle + edge * 1.6655f, height, front},
                    {bar, fieldHeight + 0.012f, 0.261f},
                    marble);
            }
        }
    }

    void addFigurePart(float across,
                       const eacp::Vector<Sweep::Station>& path,
                       float width,
                       float thickness)
    {
        constexpr auto sides = 12;
        auto figure = Sweep {};

        for (auto side = 0; side < sides; ++side)
        {
            auto turn =
                2.f * std::numbers::pi_v<float> * ((float) side + 0.5f) / sides;
            figure.section.add({.upwards = std::sin(turn) * thickness * 0.5f,
                                .outwards = std::cos(turn) * width * 0.5f});
        }

        for (auto station: path)
        {
            station.at.x = across;
            figure.path.add(station);
        }

        solids.add({std::move(figure), marble});
    }

    // Washington, on the side of Fifth Avenue.
    void addStatue(float middle)
    {
        constexpr auto front = -halfDepth;

        add({middle, 2.835f, front - 0.508f}, {2.951f, 0.583f, 1.117f}, marble);
        add({middle, 3.116f, front - 0.561f},
            {3.143f, 0.131f, 1.169f},
            shadedMarble);
        add({middle, 3.206f, front - 0.615f},
            {pedestalWidth, 0.121f, 1.237f},
            paleMarble);
        add({middle, 5.854f, front - 0.268f},
            {2.829f, 5.178f, 0.518f},
            shadedMarble);

        auto at = [&](float height, float scale)
        {
            return Sweep::Station {.at = {0.f, height, front - 0.68f},
                                   .upwards = {0.f, 0.f, 1.f},
                                   .outwards = {1.f, 0.f, 0.f},
                                   .scale = scale};
        };

        addFigurePart(middle,
                      {at(3.259f, 1.f),
                       at(4.2f, 0.84f),
                       at(5.4f, 0.8f),
                       at(6.3f, 1.f),
                       at(6.75f, 0.94f),
                       at(7.05f, 0.76f)},
                      1.14f,
                      0.86f);
        addFigurePart(middle,
                      {at(7.f, 0.56f),
                       at(7.3f, 0.6f),
                       at(7.55f, 0.94f),
                       at(7.8f, 1.f),
                       at(8.05f, 0.7f)},
                      0.5f,
                      0.54f);
    }

    void addDoor()
    {
        constexpr auto reach = 0.331f;
        add({-halfWidth - reach * 0.5f, 1.083f, 0.f},
            {reach, 2.113f, 1.08f},
            bronzeDoor);
    }

    // The raised mouldings round the head of the opening.
    void addArchivolt(float side)
    {
        constexpr auto numEdges = 36;
        constexpr auto insideWall = -0.05f;

        auto ring = Sweep {.section = {{-0.054f, insideWall},
                                       {-0.054f, 0.226f, shadedMarble},
                                       {0.098f, 0.226f, paleMarble},
                                       {0.098f, 0.144f, shadedMarble},
                                       {0.42f, 0.144f, shadedMarble},
                                       {0.42f, 0.193f, shadedMarble},
                                       {0.54f, 0.193f, paleMarble},
                                       {0.54f, insideWall, marble}}};

        for (auto edge = 0; edge <= numEdges; ++edge)
        {
            auto turn = std::numbers::pi_v<float> * (float) edge / (float) numEdges;
            auto across = -side * std::cos(turn);
            auto up = std::sin(turn);

            ring.path.add({.at = {openingRadius * across,
                                  springing + openingRadius * up,
                                  side * halfDepth},
                           .upwards = {across, up, 0.f},
                           .outwards = {0.f, 0.f, side}});
        }

        solids.add({std::move(ring), shadedMarble});
    }

    void addDentils()
    {
        constexpr auto spacing = 0.319f;
        constexpr auto width = 0.172f;
        constexpr auto height = 0.309f;
        constexpr auto length = 0.242f;
        constexpr auto middle = 18.327f;
        constexpr auto reach = 0.437f;
        constexpr auto lastOnFront = 27;
        constexpr auto lastOnEnd = 8;

        for (auto side: {-1.f, 1.f})
        {
            for (auto tooth = -lastOnFront; tooth <= lastOnFront; ++tooth)
                add({spacing * (float) tooth, middle, side * (halfDepth + reach)},
                    {width, height, length},
                    marble);

            for (auto tooth = -lastOnEnd; tooth <= lastOnEnd; ++tooth)
                add({side * (halfWidth + reach), middle, spacing * (float) tooth},
                    {length, height, width},
                    marble);
        }
    }

    void addEntablature()
    {
        constexpr auto courses =
            std::array {Course {15.576f, 15.75f, 0.177f, shadedMarble},
                        Course {15.75f, 15.91f, 0.259f, paleMarble},
                        Course {16.049f, 16.137f, 0.2f, paleMarble},
                        Course {17.743f, 17.831f, 0.2f, paleMarble},
                        Course {17.992f, 18.17f, 0.294f, paleMarble},
                        Course {18.17f, 18.51f, 0.318f, darkMarble},
                        Course {18.51f, 18.865f, 0.711f, shadedMarble},
                        Course {18.865f, 19.077f, 0.934f, paleMarble},
                        Course {19.077f, 19.299f, 0.617f, shadedMarble},
                        Course {19.299f, 19.483f, 0.368f, paleMarble}};

        for (auto& course: courses)
            addAround(0.f, 2.f * halfWidth, course);

        addDentils();
    }

    void addAttic()
    {
        constexpr auto setBack = 0.09f;
        constexpr auto wallTop = 22.13f;

        addAround(0.f, 2.f * halfWidth, {cornice, wallTop, -setBack, marble});
        addAround(0.f, 2.f * halfWidth, {22.12f, 22.403f, 0.241f, marble});

        for (auto side: {-1.f, 1.f})
            for (auto end: {-1.f, 1.f})
            {
                auto face = side * (halfDepth - setBack);
                add({end * 5.72f, 20.765f, face}, {0.104f, 2.8f, 0.32f}, paleMarble);

                for (auto height: {19.694f, 21.839f})
                    add({end * 7.1f, height, face},
                        {2.89f, 0.107f, 0.34f},
                        paleMarble);
            }
    }

    eacp::Vector<Solid> solids;
};

// The base of a pier and the statue's pedestal in front of it.
World::Ring wallsOf(float middle)
{
    constexpr auto halfBase = pierWidth * 0.5f + baseReach;
    constexpr auto baseFront = halfDepth + baseReach;
    constexpr auto halfPedestal = pedestalWidth * 0.5f;

    return {{middle - halfBase, baseFront},
            {middle + halfBase, baseFront},
            {middle + halfBase, -baseFront},
            {middle + halfPedestal, -baseFront},
            {middle + halfPedestal, -pedestalFront},
            {middle - halfPedestal, -pedestalFront},
            {middle - halfPedestal, -baseFront},
            {middle - halfBase, -baseFront}};
}

// The city's data leaves a hole in the square's paving there, a step deep.
World::Ring lawnUnderTheArch()
{
    constexpr auto west = -9.11f;
    constexpr auto east = 10.32f;
    constexpr auto north = -2.89f;
    constexpr auto south = 4.31f;

    return {{west, south}, {east, south}, {east, north}, {west, north}};
}
} // namespace WashingtonArch

Landmark washingtonArch()
{
    using namespace WashingtonArch;
    auto monument = Monument {};
    monument.addBody();

    for (auto middle: {-pierMiddle, pierMiddle})
    {
        monument.addPierCourses(middle);
        monument.addPierPanels(middle);
        monument.addStatue(middle);
    }

    monument.addDoor();

    for (auto side: {-1.f, 1.f})
        monument.addArchivolt(side);

    monument.addEntablature();
    monument.addAttic();

    return {.name = "Washington Square Arch",
            .bins = {1088400},
            .frame = {{-211.415f, -997.845f}, -0.00427f},
            .solids = std::move(monument.solids),
            .streetWalls = {wallsOf(-pierMiddle), wallsOf(pierMiddle)},
            .paving = {lawnUnderTheArch()}};
}
} // namespace blendiny::Landmarks
