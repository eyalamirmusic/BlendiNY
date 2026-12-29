#pragma once

#include <blendiny/Render/Mesh.h>

namespace SidewalkReference
{
using blendiny::Render::Vec3;

// The original's concrete sidewalk 4 m or more from any kerb and away from shops,
// where the scan shows its average.
struct Concrete
{
    // The linear colour of a sidewalk that is `average` on average.
    Vec3 colourWith(const Vec3& average) const;

    // Relative to the original's bare concrete.
    Vec3 shade;

    // From 0 to 1.
    float gum = 0.f;
    Vec3 gumColour;
    float gumRim = 0.f;

    // How much dirt along the joints darkens the concrete, from 0 to 1.
    float dirt = 0.f;

    // How much less rough than bare concrete.
    float smoothness = 0.f;
};

// x and y are metres on the street grid.
Concrete concreteAt(double x, double y);
} // namespace SidewalkReference
