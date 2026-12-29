#pragma once

#include <blendiny/Render/Mesh.h>

namespace RoadWearReference
{
using blendiny::Render::Vec3;

struct Road
{
    // From 0 to 1 each.
    float age = 0.f;
    float wear = 0.f;
};

// The linear colour of the original's asphalt far from traffic, where the scan shows
// its average. x and y are metres on the street grid.
Vec3 colourAt(double x, double y, const Road& road);

// Whether the road was dug up somewhere in the cell around that place.
bool hasCutNear(double x, double y);
} // namespace RoadWearReference
