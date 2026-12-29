#pragma once

#include <blendiny/Render/Mesh.h>

namespace SohoStoneReference
{
using blendiny::Render::Vec3;

struct Place
{
    // World metres.
    double x = 0.0;
    double z = 0.0;

    double fromKerb = 0.0;
    double toJoint = 0.0;

    // Up, or level on the face of a kerb, whose x and z are folded out by its height.
    Vec3 outward {0.f, 1.f, 0.f};
};

struct Stone
{
    // Linear.
    Vec3 colour;
    Vec3 normal;
    float roughness = 0.f;

    // How far the original's stains, dirt and gum darken the slab, from 0 to 1.
    float stain = 0.f;
};

// The original's slab. `scan` is its picture at this place, linear.
Stone stoneAt(const Place& place, const Vec3& tint, const Vec3& scan);
} // namespace SohoStoneReference
