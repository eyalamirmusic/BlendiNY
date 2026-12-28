#pragma once

#include "BuildingLook.h"
#include "ScreenPanel.h"

#include <eacp/Core/Maths/Vec.h>

#include <cstdint>
#include <initializer_list>

namespace blendiny::Shapes
{
using eacp::Maths::Vec3;

struct RoofDetailVertex
{
    // World metres.
    Vec3 position;
    Vec3 normal;

    SrgbColour colour;
    bool isMetal = false;
};

// Triangles are counter-clockwise seen from outside.
struct RoofDetailMesh
{
    // A flat convex face, whose corners run counter-clockwise seen from outside.
    void addFace(std::initializer_list<Vec3> corners, SrgbColour colour);

    void addTriangle(const RoofDetailVertex& a,
                     const RoofDetailVertex& b,
                     const RoofDetailVertex& c);

    eacp::Vector<RoofDetailVertex> vertices;
    eacp::Vector<std::uint32_t> indices;

    // Not among the triangles. City::meshesOf() draws those of landmarks; elsewhere
    // they are left out.
    eacp::Vector<ScreenPanel> screens {};
};
} // namespace blendiny::Shapes
