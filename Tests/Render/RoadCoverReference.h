#pragma once

#include <blendiny/Render/Mesh.h>

#include <optional>

namespace RoadCoverReference
{
using blendiny::Render::Vec3;

// Everything along the street grid, in metres.
struct Cover
{
    double x = 0.0;
    double y = 0.0;
    double radius = 0.0;
};

// Where the original has a cover in that cell, on any road.
std::optional<Cover> coverIn(int column, int row);

struct Iron
{
    // Linear.
    Vec3 colour;
    float roughness = 0.f;
};

// The original's iron up close, inside a cover's edge.
Iron ironAt(int column, int row, double x, double y);
} // namespace RoadCoverReference
